/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

/*
  Results screen of the modern game, art made by tools/fnfimport/results.py
  The game's screen is 1280x720. Here one pixel is 4 of its pixels, the
  characters stand on the bottom, and the box with the numbers is taller.
*/

#include "results.h"

#include "boot/gfx.h"
#include "boot/io.h"
#include "boot/audio.h"
#include "boot/mem.h"
#include "boot/pad.h"
#include "boot/timer.h"
#include "boot/main.h"
#include "boot/stage.h"
#include "boot/lz4.h"

#include "resultsart.h"

//File format
typedef struct
{
	u16 ticks;
	s16 loop; //Tick to go back to, -1 stops at the end
	s16 start, z;
	u16 vram[2][2]; //Two places, so that the picture on the screen is never changed
	u16 clut[2];
	u32 frame, seq;
	u16 pal[16];
	u32 pad;
} ResLayer;
typedef struct { s16 x, y; u16 w, h; u32 data; } ResFrame;
typedef struct { char magic[4]; u32 layers; ResLayer layer[0]; } ResFile;

typedef struct
{
	const ResFile *file;
	const ResLayer *layer;
	s16 frame, start;
	u8 side;
} Layer;

enum { Layer_System, Layer_Title, Layer_Ratings, Layer_Score, Layer_Pages };
enum { Rank_Loss, Rank_Good, Rank_Great, Rank_Excellent, Rank_Perfect };
enum { Sfx_Scroll, Sfx_Confirm };

#define TICKS(x) ((x) * 1024 / 24)  //1/24 seconds
#define SEC(x)   ((x) * 1024 / 100) //1/100 seconds

#define UNPACK_SIZE 0x9700

#define TITLE_LEFT 130 //The words end here
#define SLOPE(x) (((x) * 79) >> 10) //They go up to the right

static u8 *unpack;
static u16 pal_clut[COUNT_OF(res_pal)];

static void Results_Upload(const ResFile *file, const ResLayer *layer, const ResFrame *frame, u8 side)
{
	if (frame->w == 0)
		return;
	if (Lz4_Unpack((const u8*)file + frame->data, unpack, UNPACK_SIZE) == 0)
	{
		sprintf(error_msg, "[Results_Upload] Picture doesn't fit");
		ErrorLock();
	}
	RECT rect = {layer->vram[side][0], layer->vram[side][1], frame->w >> 2, frame->h};
	LoadImage(&rect, (u32*)unpack);
	DrawSync(0);
}

static const ResFrame *Results_GetFrame(const Layer *this, u8 i)
{
	return (const ResFrame*)((const u8*)this->file + this->layer->frame) + i;
}

static void Results_InitLayer(Layer *this, const ResFile *file, u8 i)
{
	this->file = file;
	this->layer = &file->layer[i];
	this->frame = -1;
	this->start = this->layer->start;
	this->side = 0;
	
	RECT rect = {this->layer->clut[0], this->layer->clut[1], 16, 1};
	LoadImage(&rect, (u32*)this->layer->pal);
	DrawSync(0);
}

static void Results_DrawLayer(Layer *this, s32 tick)
{
	//Get frame
	tick -= this->start;
	if (tick < 0)
		return;
	const ResLayer *layer = this->layer;
	if (tick >= layer->ticks)
		tick = (layer->loop < 0) ? (layer->ticks - 1) : (layer->loop + (tick - layer->loop) % (layer->ticks - layer->loop));
	u8 i = ((const u8*)this->file + layer->seq)[tick];
	const ResFrame *frame = Results_GetFrame(this, i);
	if (i != this->frame)
	{
		this->frame = i;
		this->side ^= 1;
		Results_Upload(this->file, layer, frame, this->side);
	}
	
	//Draw it in pieces that fit in a texture page
	Gfx_Tex tex;
	tex.clut = getClut(layer->clut[0], layer->clut[1]);
	for (u16 x = 0; x < frame->w; x += 128)
	{
		u16 vx = layer->vram[this->side][0] + (x >> 2);
		u16 vy = layer->vram[this->side][1];
		tex.tpage = getTPage(0, 0, vx & ~63, vy & 256);
		RECT src = {(vx & 63) << 2, vy & 255, (frame->w - x < 128) ? (frame->w - x) : 128, frame->h};
		Gfx_BlitTexCol(&tex, &src, frame->x + x, frame->y, 0x80, 0x80, 0x80);
	}
}

static void Results_Tex(Gfx_Tex *tex, u16 i)
{
	tex->tpage = getTPage(0, 0, 832 + ((res_spr[i].page >> 1) << 6), (res_spr[i].page & 1) << 8);
	tex->clut = pal_clut[res_spr[i].pal];
}

static void Results_DrawSprite(u16 i, s32 x, s32 y, s32 left, u8 r, u8 g, u8 b)
{
	RECT src = {res_spr[i].u, res_spr[i].v, res_spr[i].w, res_spr[i].h};
	if (x < left)
	{
		if (left - x >= src.w)
			return;
		src.x += left - x;
		src.w -= left - x;
		x = left;
	}
	if (x >= SCREEN_WIDTH || y >= SCREEN_HEIGHT || y + src.h <= 0)
		return;
	Gfx_Tex tex;
	Results_Tex(&tex, i);
	Gfx_BlitTexCol(&tex, &src, x, y, r, g, b);
}

//Easing: x is 0 to 1
static fixed_t Results_Ease(fixed_t time, fixed_t length, u8 power)
{
	if (time <= 0)
		return 0;
	if (time >= length)
		return FIXED_UNIT;
	fixed_t left = FIXED_UNIT - FIXED_DIV(time, length), x = left;
	while (--power)
		x = FIXED_MUL(x, left);
	return FIXED_UNIT - x;
}

static void Results_Number(u16 spr, u32 number, s32 x, s32 y, s32 step, u8 r, u8 g, u8 b)
{
	char text[12];
	sprintf(text, "%d", (int)number);
	for (const char *c = text; *c != '\0'; c++, x += step)
		Results_DrawSprite(spr + *c - '0', x, y, 0, r, g, b);
}

static u8 Results_Rank(const ResultTally *tally, u8 *clear)
{
	s32 good = tally->hits[0] + tally->hits[1] - tally->missed;
	if (good < 0)
		good = 0;
	if (good > tally->total)
		good = tally->total;
	*clear = tally->total ? (good * 100 / tally->total) : 0;
	if (tally->total == 0)
		return Rank_Loss;
	if (good == tally->total)
		return Rank_Perfect;
	if (good * 10 >= tally->total * 9)
		return Rank_Excellent;
	if (good * 10 >= tally->total * 8)
		return Rank_Great;
	if (good * 10 >= tally->total * 6)
		return Rank_Good;
	return Rank_Loss;
}

static s32 Results_FontChar(char c)
{
	static const char font[] = RES_FONT;
	for (u8 i = 0; font[i] != '\0'; i++)
		if (font[i] == c)
			return i;
	return -1;
}

void Results_Run(const ResultTally *tally, u8 stage_id, u8 diff, boolean story)
{
	//In 1/24 seconds: loss, good, great, excellent, perfect
	static const u8 time_music[] = {2, 3, 5, 0, 95};
	static const u8 time_char[]  = {95, 95, 95, 97, 95};
	static const u8 time_rank[]  = {186, 107, 109, 122, 129};
	static const char file_rank[] = {'L', 'O', 'G', 'E', 'P'};
	static const u8 file_music[] = {3, 1, 1, 0, 2};
	
	//Who, what and how
	boolean pico = false;
	const char *title = "";
	for (u8 i = 0; i < COUNT_OF(res_title); i++)
	{
		if (res_title[i].stage == stage_id)
		{
			pico = res_title[i].pico;
			title = story ? res_title[i].week : res_title[i].song;
		}
	}
	u8 clear;
	u8 rank = Results_Rank(tally, &clear);
	
	//Load everything
	IO_Data sfx = IO_Read("\\RESULTS\\RESULTS.SFX;1");
	Audio_LoadSfx(sfx);
	Mem_Free(sfx);
	
	char path[32];
	IO_Data common = IO_Read("\\RESULTS\\COMMON.RES;1");
	char file = file_rank[rank];
	if (pico && rank == Rank_Excellent)
		file = 'G'; //He has one for both
	sprintf(path, "\\RESULTS\\%s%c.RES;1", pico ? "PC" : "BF", file);
	IO_Data chars = IO_Read(path);
	unpack = Mem_Alloc(UNPACK_SIZE);
	if (common == NULL || chars == NULL || unpack == NULL)
	{
		sprintf(error_msg, "[Results_Run] Out of memory");
		ErrorLock();
	}
	
	const ResFile *common_file = (const ResFile*)common, *char_file = (const ResFile*)chars;
	Layer ui[Layer_Pages], person[2];
	for (u8 i = 0; i < Layer_Pages; i++)
		Results_InitLayer(&ui[i], common_file, i);
	for (u32 i = Layer_Pages; i < common_file->layers; i++)
	{
		Layer page;
		Results_InitLayer(&page, common_file, i);
		Results_Upload(common_file, page.layer, Results_GetFrame(&page, 0), 0);
	}
	for (u8 i = 0; i < COUNT_OF(res_pal); i++)
	{
		RECT rect = {320 + (i << 4), 511, 16, 1};
		LoadImage(&rect, (u32*)res_pal[i]);
		DrawSync(0);
		pal_clut[i] = getClut(rect.x, rect.y);
	}
	for (u32 i = 0; i < char_file->layers; i++)
	{
		Results_InitLayer(&person[i], char_file, i);
		person[i].start += time_char[rank];
	}
	
	sprintf(path, "\\RESULTS\\%s%d.MUS;1", pico ? "PC" : "BF", file_music[rank]);
	Audio_LoadMus(path);
	boolean music = false;
	
	//Text above the character
	u16 title_w = 0;
	for (const char *c = title; *c != '\0'; c++)
		title_w += 22; //Half pixels
	title_w = (title_w >> 1) + 4;
	s32 small_x = 139 + res_spr[SPR_DIFF + diff].w + 15;
	s32 title_x = small_x + 29;
	fixed_t text_time = 0, text_move = 0;
	boolean text_moving = false, text_again = false;
	
	u8 count = (clear > 36) ? (clear - 36) : 0;
	const u8 count_from = count;
	boolean counted = false;
	
	fixed_t time = 0, out = 0;
	Gfx_SetClear(0xFE, 0xCC, 0x5C);
	Timer_Reset();
	pad_state.press = 0;
	
	while (1)
	{
		Timer_Tick();
		Pad_Update();
		fixed_t dt = timer_dt;
		if (dt > FIXED_DEC(1,10))
			dt = FIXED_DEC(1,10);
		time += dt;
		s32 tick = (time * 24) >> FIXED_SHIFT;
		
		//Music
		if (!music && tick >= time_music[rank])
		{
			music = true;
			Audio_PlayMus(true);
			Audio_SetVolume(0, 0x3FFF, 0x0000);
			Audio_SetVolume(1, 0x0000, 0x3FFF);
		}
		
		//Leave
		if ((pad_state.press & (PAD_START | PAD_CROSS | PAD_CIRCLE)) && out == 0)
			out = 1;
		if (out > 0)
		{
			out += dt;
			fixed_t volume = FIXED_UNIT - FIXED_DIV(out, FIXED_DEC(8,10));
			if (volume <= 0)
				break;
			if (music)
			{
				Audio_SetVolume(0, 0x3FFF * volume >> FIXED_SHIFT, 0x0000);
				Audio_SetVolume(1, 0x0000, 0x3FFF * volume >> FIXED_SHIFT);
			}
			u8 dark = (0xFF * (FIXED_UNIT - volume)) >> FIXED_SHIFT;
			RECT rect = {0, 0, SCREEN_WIDTH, SCREEN_HEIGHT};
			Gfx_BlendRect(&rect, dark, dark, dark, 2);
		}
		
		//Count the percentage, with a tick for each step
		fixed_t count_time = time - TICKS(37);
		if (count_time >= 0 && !counted)
		{
			u8 now = count_from + (((clear - count_from) * Results_Ease(count_time, TICKS(58), 4) + (FIXED_UNIT >> 1)) >> FIXED_SHIFT);
			if (count_time >= TICKS(58))
			{
				now = clear;
				counted = true;
				Audio_PlaySfx(Sfx_Confirm);
			}
			else if (now != count)
			{
				Audio_PlaySfx(Sfx_Scroll);
			}
			count = now;
		}
		
		//Draw, from front to back. White flash at the start of the numbers and at the rank
		fixed_t flash = 0;
		if (tick >= time_rank[rank])
			flash = FIXED_UNIT - FIXED_DIV(time - TICKS(time_rank[rank]), TICKS(14));
		else if (count_time >= 0)
			flash = FIXED_UNIT - FIXED_DIV(count_time, TICKS(5));
		
		//Score, eight digits that spin until they stop
		if (count_time >= 0)
		{
			char text[12];
			sprintf(text, "%d", (int)((tally->score > 99999999) ? 99999999 : tally->score));
			s32 digits = strlen(text);
			if (tally->score == 0)
				digits = 0;
			for (s32 i = 0; i < 10; i++)
			{
				u16 spr = SPR_SCORE + 20;
				s32 k = i - (10 - digits);
				if (k >= 0)
				{
					u8 digit = text[k] - '0';
					fixed_t t = count_time - TICKS(i - 1);
					if (t >= TICKS(41 + 23 + digits - i + 1))
						spr = SPR_SCORE + digit + ((t < TICKS(41 + 23 + digits - i + 3)) ? 10 : 0);
					else if (t >= TICKS(41))
						spr = SPR_SCORE + ((digit * Results_Ease(t - TICKS(41), TICKS(23), 2)) >> FIXED_SHIFT);
					else if (t >= 0)
						spr = SPR_SCORE + (((t * 24) >> FIXED_SHIFT) % 10);
				}
				Results_DrawSprite(spr, 18 + i * 17, 202, 0, 0x80, 0x80, 0x80);
			}
		}
		
		//How many of each
		{
			static const struct { s16 x, y; u8 r, g, b; } rows[7] = {
				{98,  55, 0x80, 0x80, 0x80},
				{98,  71, 0x80, 0x80, 0x80},
				{60,  96, 0x45, 0x73, 0x4F},
				{55, 114, 0x45, 0x65, 0x73},
				{50, 131, 0x73, 0x68, 0x45},
				{58, 149, 0x73, 0x46, 0x45},
				{68, 166, 0x63, 0x45, 0x73},
			};
			const u16 number[7] = {
				tally->hits[0] + tally->hits[1] + tally->hits[2] + tally->hits[3], tally->max_combo,
				tally->hits[0], tally->hits[1], tally->hits[2], tally->hits[3], tally->missed
			};
			for (u8 i = 0; i < 7; i++)
			{
				fixed_t t = time - SEC(120 + 30 * i);
				if (t < 0)
					break;
				s32 x = rows[i].x - ((i < 2 && number[0] >= 1000) ? 8 : 0);
				Results_Number(SPR_TALLY, (number[i] * Results_Ease(t, SEC(50), 4)) >> FIXED_SHIFT, x, rows[i].y, 11, rows[i].r, rows[i].g, rows[i].b);
			}
		}
		
		for (u8 i = Layer_Pages; i-- > 0;)
			Results_DrawLayer(&ui[i], tick);
		
		//Bar at the top
		{
			s32 y = -38 + (38 * Results_Ease(time - TICKS(3), TICKS(7), 4) >> FIXED_SHIFT);
			POINT p[4] = {{0, 0}, {SCREEN_WIDTH, 0}, {0, y + 37}, {SCREEN_WIDTH, y + 16}};
			if (y + 16 < 0)
				p[1].x = SCREEN_WIDTH * (y + 37) / 21, p[3].x = p[1].x, p[3].y = 0;
			if (y + 37 > 0)
				Gfx_DrawRectArb(&p[0], &p[1], &p[2], &p[3], 0, 0, 0);
		}
		
		//Difficulty, percentage and title, on a slope. They go to the left, and then come back.
		{
			text_time += dt;
			if (!text_moving && (text_again ? (text_time >= SEC(300)) : (tick >= time_char[rank] + 60)))
			{
				text_moving = true;
				text_time = 0;
			}
			if (text_moving)
			{
				fixed_t speed = (text_time >= SEC(70)) ? FIXED_UNIT : FIXED_MUL(FIXED_DIV(text_time, SEC(70)), FIXED_DIV(text_time, SEC(70)));
				text_move += FIXED_MUL(speed, dt) * 15;
			}
			s32 move = text_move >> FIXED_SHIFT;
			if (text_moving && title_x + title_w - move < 25)
			{
				text_moving = false;
				text_again = true;
				text_time = 0;
				text_move = 0;
				move = 0;
			}
			
			fixed_t show = text_moving ? SEC(300) : text_time;
			s32 y = SLOPE(move);
			s32 diff_y = -20 + (49 * Results_Ease(show - SEC(80), SEC(50), 6) >> FIXED_SHIFT) + y;
			s32 small_y = -20 + (47 * Results_Ease(show - SEC(85), SEC(50), 6) >> FIXED_SHIFT) + y;
			s32 title_y = -20 + (45 * Results_Ease(show - SEC(90), SEC(50), 6) >> FIXED_SHIFT) + y;
			
			s32 x = (title_x - move) << 1;
			for (const char *c = title; *c != '\0'; c++, x += 22)
			{
				if ((x >> 1) >= SCREEN_WIDTH)
					break;
				s32 glyph = Results_FontChar(*c);
				if (glyph >= 0)
					Results_DrawSprite(SPR_FONT + glyph, x >> 1, title_y - SLOPE((x >> 1) + move - title_x), TITLE_LEFT, 0x80, 0x80, 0x80);
			}
			Results_DrawSprite(SPR_DIFF + diff, 139 - move, diff_y, TITLE_LEFT, 0x80, 0x80, 0x80);
			if (tick >= time_char[rank])
			{
				u8 col = (time - TICKS(time_char[rank]) < SEC(40)) ? 0xFF : 0x80;
				s32 at = (clear < 10) ? 1 : (clear >= 100) ? -1 : 0;
				char text[4];
				sprintf(text, "%d", clear);
				Results_DrawSprite(SPR_SMALL, small_x + 13 - move, small_y, TITLE_LEFT, col, col, col);
				for (const char *c = text; *c != '\0'; c++, at++)
					Results_DrawSprite(SPR_SMALL + 1 + *c - '0', small_x - 8 + at * 10 - move, small_y - at, TITLE_LEFT, col, col, col);
			}
		}
		
		//Name of the rank, up along the right side
		if (tick >= time_rank[rank])
		{
			fixed_t t = time - TICKS(time_rank[rank]);
			u8 blink = (t * 12) >> FIXED_SHIFT;
			if (blink >= 3 || (blink & 1) == 0)
			{
				u16 step = res_spr[SPR_VERT + rank].h + 8;
				s32 y = 25;
				if (t > TICKS(30))
					y -= ((t - TICKS(30)) * 20) >> FIXED_SHIFT;
				y %= step;
				for (y -= step; y < SCREEN_HEIGHT; y += step)
					Results_DrawSprite(SPR_VERT + rank, SCREEN_WIDTH - 11, y, 0, 0x80, 0x80, 0x80);
			}
		}
		
		//Character
		for (u8 i = char_file->layers; i-- > 0;)
			Results_DrawLayer(&person[i], tick);
		
		//Percentage. It flashes when it's there, and then fades
		if (count_time >= 0 && count_time < TICKS(58) + SEC(125))
		{
			fixed_t t = count_time - TICKS(58);
			u8 col = (t >= 0 && t < SEC(40)) ? 0xFF : 0x80;
			if (t < SEC(100) || (frame_count & 1))
			{
				char text[4];
				sprintf(text, "%d", count);
				u8 len = strlen(text);
				s32 at = (len == 1) ? 1 : (len == 3) ? -1 : 0;
				for (u8 i = 0; i < len; i++, at++)
					Results_DrawSprite(SPR_CLEAR + 1 + text[i] - '0' + ((i >= ((len == 3) ? 1 : 0)) ? 10 : 0), 207 + at * 18, 150, 0, col, col, col);
				Results_DrawSprite(SPR_CLEAR, 207, 132, 0, col, col, col);
			}
		}
		
		//Rows with the name of the rank, tilted a little
		if (tick >= time_rank[rank])
		{
			u16 spr = SPR_ROW;
			for (u8 i = 0; i < rank; i++)
				spr += (res_row[i] > 240) ? 2 : 1;
			u8 pieces = (res_row[rank] > 240) ? 2 : 1;
			u16 step = res_row[rank] + 3;
			s32 shift = ((time - TICKS(time_rank[rank])) * 7 / 4) >> FIXED_SHIFT;
			for (u8 i = 0; i < 14; i++)
			{
				s32 x = 80 + ((i & 1) ? shift : -shift);
				x = ((x % step) + step) % step - step;
				s32 y = 10 + i * 17;
				for (; x < SCREEN_WIDTH + 20; x += step)
				{
					s32 px = x;
					for (u8 k = 0; k < pieces; k++)
					{
						//Short pieces, so that they stay sharp
						Gfx_Tex tex;
						Results_Tex(&tex, spr + k);
						u16 w = res_spr[spr + k].w, h = res_spr[spr + k].h;
						for (u16 u = 0; u < w; u += 60)
						{
							u16 uw = (w - u < 60) ? (w - u) : 60;
							s32 x0 = px + u, x1 = x0 + uw;
							if (x1 <= 0 || x0 >= SCREEN_WIDTH)
								continue;
							s32 y0 = y + ((160 - x0) * 68 >> 10), y1 = y + ((160 - x1) * 68 >> 10);
							RECT src = {res_spr[spr + k].u + u, res_spr[spr + k].v, uw, h};
							POINT p[4] = {{x0, y0}, {x1, y1}, {x0, y0 + h}, {x1, y1 + h}};
							Gfx_DrawTexArb(&tex, &src, &p[0], &p[1], &p[2], &p[3]);
						}
						px += w;
					}
				}
			}
		}
		
		//Background, white when it flashes
		if (flash < 0)
			flash = 0;
		if (flash > FIXED_UNIT)
			flash = FIXED_UNIT;
		RECT rect = {0, 0, SCREEN_WIDTH, SCREEN_HEIGHT};
		Gfx_DrawRect(&rect, 0xFE + (flash >> FIXED_SHIFT), 0xC8 + ((0xFF - 0xC8) * flash >> FIXED_SHIFT), 0x5C + ((0xFF - 0x5C) * flash >> FIXED_SHIFT));
		Gfx_Flip();
	}
	
	//Leave a black screen
	Gfx_SetClear(0, 0, 0);
	for (u8 i = 0; i < 2; i++)
		Gfx_Flip();
	Audio_StopMus();
	Mem_Free(unpack);
	Mem_Free(chars);
	Mem_Free(common);
	pad_state.press = 0;
}
