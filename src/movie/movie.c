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

typedef struct
{
	u16 width, height;
	u32 bs[MOVIE_BS_SIZE / 4];
	u32 mdec[MOVIE_MDEC_SIZE / 4];
} MovieFrame;

typedef struct
{
	MovieFrame frame[2];
	u32 slice[2][SLICE_WIDTH * SCREEN_HEIGHT / 2];
	
	s32 frame_id, left;
	RECT rect;
	s16 rect_end;
	
	volatile s8 pending, ready;
	volatile u8 cur_frame, cur_slice;
} MovieContext;

static MovieContext *movie;
static StrHeader movie_header;

static void Movie_Sector(void)
{
	//Anything that isn't part of a video means that the file has ended
	CdGetSector(&movie_header, sizeof(StrHeader) / 4);
	if (movie_header.magic != 0x0160)
	{
		movie->ready = -1;
		return;
	}
	if (movie_header.type != 0x8001 || movie_header.sector >= MOVIE_BS_SIZE / 2016)
		return;
	if ((s32)movie_header.frame < movie->frame_id)
	{
		movie->ready = -1;
		return;
	}
	
	if ((s32)movie_header.frame > movie->frame_id)
	{
		//Don't show a frame with missing sectors
		if (movie->left == 0 && movie->frame_id >= 0)
			movie->ready = 1;
		movie->frame_id = movie_header.frame;
		movie->left = movie_header.sectors;
		movie->cur_frame ^= 1;
		
		MovieFrame *next = &movie->frame[movie->cur_frame];
		next->width = (movie_header.width + 15) & ~15;
		next->height = (movie_header.height + 15) & ~15;
	}
	
	movie->left--;
	CdGetSector(&movie->frame[movie->cur_frame].bs[(2016 / 4) * movie_header.sector], 2016 / 4);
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
	LoadImage(&movie->rect, movie->slice[movie->cur_slice]);
	movie->cur_slice ^= 1;
	movie->rect.x += SLICE_WIDTH;
	if (movie->rect.x < movie->rect_end)
		DecDCTout((uint32_t*)movie->slice[movie->cur_slice], SLICE_WIDTH * movie->rect.h / 2);
}

static void Movie_IRQ_CD(CdlIntrResult event, u8 *payload)
{
	(void)payload;
	if (event != CdlDataReady)
		return;
	if (DecDCTinSync(1))
		movie->pending = 1;
	else
		Movie_Sector();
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
	
	u8 half = 0;
	boolean first = true;
	
	Pad_Update();
	while (1)
	{
		//Wait for the next frame
		int start = VSync(-1);
		while (movie->ready == 0 && VSync(-1) - start < MOVIE_TIMEOUT)
			__asm__ volatile("");
		if (movie->ready <= 0)
			break;
		movie->ready = 0;
		MovieFrame *frame = &movie->frame[movie->cur_frame ^ 1];
		
		//Skip with START
		Pad_Update();
		if (pad_state.press & PAD_START)
			break;
		
		//Unpack it
		VLC_Context vlc;
		if (DecDCTvlcStart(&vlc, (uint32_t*)frame->mdec, MOVIE_MDEC_SIZE / 4, (const uint32_t*)frame->bs))
			continue;
		
		//Show the last one
		DecDCTinSync(0);
		DecDCToutSync(0);
		while (movie->rect.x < movie->rect_end)
			__asm__ volatile("");
		DrawSync(0);
		if (!first)
		{
			VSync(0);
			PutDispEnv(&disp[half]);
			SetDispMask(1);
			half ^= 1;
		}
		first = false;
		
		//Decode this one into the other half
		DecDCTin((const uint32_t*)frame->mdec, DECDCT_MODE_16BPP);
		movie->rect.x = (SCREEN_WIDTH - frame->width) / 2;
		movie->rect.y = half * SCREEN_HEIGHT + (SCREEN_HEIGHT - frame->height) / 2;
		movie->rect.w = SLICE_WIDTH;
		movie->rect.h = frame->height;
		movie->rect_end = movie->rect.x + frame->width;
		DecDCTout((uint32_t*)movie->slice[movie->cur_slice], SLICE_WIDTH * frame->height / 2);
	}
	
	//Let the last frame finish, or the MDEC is left waiting
	int start = VSync(-1);
	while (movie->rect.x < movie->rect_end && VSync(-1) - start < 10)
		__asm__ volatile("");
	DrawSync(0); //Changing the DMA callbacks during the last upload would lose its interrupt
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
