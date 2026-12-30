/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

/*
  Video player for .STR files made by tools/fnfimport/movies.py
  Sectors are put together into frames, unpacked by the CPU, decoded by the
  MDEC in vertical slices, and uploaded straight to the hidden half of the
  screen. The CD drive plays the sound on its own.
  Based on the strvideo example of PSn00bSDK (C) 2022-2023 spicyjpeg, MPL.
*/

#include "movie.h"

#include "boot/gfx.h"
#include "boot/io.h"
#include "boot/audio.h"
#include "boot/mem.h"
#include "boot/pad.h"
#include "boot/main.h"

#include <psxpress.h>

#define SLICE_WIDTH 16

#define MOVIE_BS_SIZE   (20 * 2016)
#define MOVIE_MDEC_SIZE 0x18000

#define MOVIE_TIMEOUT 180 //Frames without any video before giving up

//Header of every sector with video
typedef struct
{
	u16 magic, type;
	u16 sector, sectors;
	u32 frame, length;
	u16 width, height;
	u8 bs_header[8];
	u32 reserved;
} StrHeader;

//Frames wait in a ring until the CPU has unpacked them. A frame that comes when all
//places are taken is left out, so a slow CPU shows fewer frames instead of broken ones.
#define MOVIE_FRAMES 3

typedef struct
{
	u16 width, height;
	volatile u8 state;
	u32 id;
	u32 bs[MOVIE_BS_SIZE / 4];
} MovieFrame;

enum { Frame_Free, Frame_Fill, Frame_Full };

typedef struct
{
	MovieFrame frame[MOVIE_FRAMES];
	u32 mdec[2][MOVIE_MDEC_SIZE / 4];
	u32 slice[2][SLICE_WIDTH * SCREEN_HEIGHT / 2];
	
	s32 frame_id, left; //Frame that's being read
	MovieFrame *fill;
	RECT rect;
	volatile s16 rect_x;
	s16 rect_end;
	
	volatile u8 pending, ended;
	volatile u8 cur_slice;
} MovieContext;

static MovieContext *movie;
static StrHeader movie_header;

static void Movie_Sector(void)
{
	//Anything that isn't part of a video means that the file has ended
	if (movie->ended)
		return;
	CdGetSector(&movie_header, sizeof(StrHeader) / 4);
	if (movie_header.magic != 0x0160 || ((s32)movie_header.frame < movie->frame_id && movie_header.type == 0x8001))
	{
		movie->ended = 1;
		SpuSetCommonCDVolume(0, 0); //The drive is already at the sound of the next file
		return;
	}
	if (movie_header.type != 0x8001 || movie_header.sector >= MOVIE_BS_SIZE / 2016)
		return;
	
	if ((s32)movie_header.frame > movie->frame_id)
	{
		//A frame with missing sectors is left out
		if (movie->fill != NULL)
			movie->fill->state = Frame_Free;
		movie->fill = NULL;
		movie->frame_id = movie_header.frame;
		movie->left = movie_header.sectors;
		
		for (u8 i = 0; i < MOVIE_FRAMES; i++)
		{
			MovieFrame *next = &movie->frame[i];
			if (next->state != Frame_Free)
				continue;
			next->state = Frame_Fill;
			next->id = movie_header.frame;
			next->width = (movie_header.width + 15) & ~15;
			next->height = (movie_header.height + 15) & ~15;
			movie->fill = next;
			break;
		}
	}
	
	if (movie->fill == NULL)
		return;
	CdGetSector(&movie->fill->bs[(2016 / 4) * movie_header.sector], 2016 / 4);
	if (--movie->left == 0)
	{
		movie->fill->state = Frame_Full;
		movie->fill = NULL;
	}
}

static void Movie_IRQ_MDEC(void)
{
	//The CD can't use DMA at the same time as the MDEC, so its sector waited until now
	if (movie->pending)
	{
		Movie_Sector();
		movie->pending = 0;
	}
	
	//Upload this slice and start with the next one
	if (movie->rect_x >= movie->rect_end)
		return;
	movie->rect.x = movie->rect_x;
	LoadImage(&movie->rect, movie->slice[movie->cur_slice]);
	movie->cur_slice ^= 1;
	movie->rect_x += SLICE_WIDTH;
	if (movie->rect_x < movie->rect_end)
		DecDCTout((uint32_t*)movie->slice[movie->cur_slice], SLICE_WIDTH * movie->rect.h / 2);
}

static void Movie_IRQ_CD(CdlIntrResult event, u8 *payload)
{
	(void)payload;
	if (event != CdlDataReady)
		return;
	if (movie->rect_x < movie->rect_end && DecDCTinSync(1))
		movie->pending = 1;
	else
		Movie_Sector();
}

static void Movie_Wait(void)
{
	//Wait until the last frame is on the screen. If the MDEC got stuck, start it again.
	int start = VSync(-1);
	while (movie->rect_x < movie->rect_end)
	{
		if (VSync(-1) - start < 15)
			continue;
		EnterCriticalSection();
		movie->rect_x = movie->rect_end;
		movie->pending = 0;
		ExitCriticalSection();
		DecDCTReset(0);
		break;
	}
	DrawSync(0);
}

static MovieFrame *Movie_Next(void)
{
	//The oldest frame that's complete
	MovieFrame *next = NULL;
	for (u8 i = 0; i < MOVIE_FRAMES; i++)
	{
		MovieFrame *frame = &movie->frame[i];
		if (frame->state == Frame_Full && (next == NULL || frame->id < next->id))
			next = frame;
	}
	return next;
}

static volatile u8 movie_stop; //Sectors that came after the end

static void Movie_IRQ_Stop(CdlIntrResult event, u8 *payload)
{
	(void)payload;
	if (event == CdlDataReady)
		movie_stop = 1;
}

static void Movie_Clear(void)
{
	//Clear both halves of the screen
	RECT screen = {0, 0, SCREEN_WIDTH, SCREEN_HEIGHT * 2};
	DrawSync(0);
	GPU_GP0 = 0x02000000;
	GPU_GP0 = (screen.y << 16) | screen.x;
	GPU_GP0 = (screen.h << 16) | screen.w;
	DrawSync(0);
}

void Movie_Run(const char *path)
{
	extern DISPENV disp[2];
	
	//Find file, this also stops the music
	CdlFILE file;
	IO_FindFile(&file, path);
	
	movie = Mem_Alloc(sizeof(MovieContext));
	if (movie == NULL)
		return;
	memset(movie, 0, sizeof(MovieContext));
	movie->frame_id = -1;
	
	Movie_Clear();
	
	//The decompressor uses the GTE
	u32 sr;
	__asm__ volatile("mfc0 %0, $12; nop" : "=r"(sr));
	sr |= 0x40000000;
	__asm__ volatile("mtc0 %0, $12; nop; nop" : : "r"(sr));
	
	DecDCTReset(0);
	DecDCTvlcCopyTableV3((VLC_TableV3*)0x1F800000);
	
	EnterCriticalSection();
	DMACallback(1, Movie_IRQ_MDEC);
	CdReadyCallback(Movie_IRQ_CD);
	ExitCriticalSection();
	
	//Start reading
	SpuSetCommonCDVolume(0x7FFF, 0x7FFF);
	CdSync(0, NULL);
	u8 mode = CdlModeRT | CdlModeSpeed;
	CdControlB(CdlSetmode, &mode, NULL);
	CdControlB(CdlSetloc, (u8*)&file.pos, NULL);
	CdControlB(CdlReadS, NULL, NULL);
	
	u8 half = 0, cur_mdec = 0;
	boolean first = true;
	
	Pad_Update();
	while (1)
	{
		//Wait for the next frame
		int start = VSync(-1);
		MovieFrame *frame;
		while ((frame = Movie_Next()) == NULL && !movie->ended && VSync(-1) - start < MOVIE_TIMEOUT)
			__asm__ volatile("");
		if (frame == NULL)
			break;
		
		//Skip with START
		Pad_Update();
		if (pad_state.press & PAD_START)
			break;
		
		//Unpack it, its place in the ring is free after that
		u32 *mdec = movie->mdec[cur_mdec];
		u16 width = frame->width, height = frame->height;
		VLC_Context vlc;
		int error = DecDCTvlcStart(&vlc, (uint32_t*)mdec, MOVIE_MDEC_SIZE / 4, (const uint32_t*)frame->bs);
		frame->state = Frame_Free;
		if (error || height > SCREEN_HEIGHT || width > SCREEN_WIDTH)
			continue;
		cur_mdec ^= 1;
		
		//Show the last one
		Movie_Wait();
		if (!first)
		{
			VSync(0);
			PutDispEnv(&disp[half]);
			SetDispMask(1);
			half ^= 1;
		}
		first = false;
		
		//Decode this one into the other half
		movie->rect.y = half * SCREEN_HEIGHT + (SCREEN_HEIGHT - height) / 2;
		movie->rect.w = SLICE_WIDTH;
		movie->rect.h = height;
		EnterCriticalSection();
		movie->rect_end = (SCREEN_WIDTH + width) / 2;
		movie->rect_x = (SCREEN_WIDTH - width) / 2;
		ExitCriticalSection();
		DecDCTin((const uint32_t*)mdec, DECDCT_MODE_16BPP);
		DecDCTout((uint32_t*)movie->slice[movie->cur_slice], SLICE_WIDTH * height / 2);
	}
	
	//Let the last frame finish, or the MDEC is left waiting
	Movie_Wait(); //Changing the DMA callbacks during the last upload would lose its interrupt
	EnterCriticalSection();
	CdReadyCallback(Movie_IRQ_Stop);
	DMACallback(1, NULL);
	ExitCriticalSection();
	
	//Stop reading. A command sent just as a sector arrives can get lost, so check that no more come.
	for (int i = 0; i < 5; i++)
	{
		CdSync(0, NULL);
		FastEnterCriticalSection();
		CdControlF(CdlPause, NULL);
		FastExitCriticalSection();
		for (int j = 0; j < 8; j++)
			VSync(0);
		CdSync(0, NULL);
		
		movie_stop = 0;
		for (int j = 0; j < 4; j++)
			VSync(0);
		if (movie_stop == 0)
			break;
	}
	CdReadyCallback(NULL);
	
	DecDCTReset(1);
	Movie_Clear();
	Mem_Free(movie);
	pad_state.press = 0;
}
