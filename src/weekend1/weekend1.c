/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#include "weekend1/weekend1.h"

#include "boot/stage.h"
#include "boot/archive.h"
#include "boot/main.h"
#include "boot/mem.h"
#include "boot/timer.h"

//Charts, made by tools/fnfimport/song.py
#define CHART(name) static u8 name[] __attribute__((aligned(4)))

#ifdef WEEKEND1_BF

CHART(darnell_bf_easy)   = {
	#include "iso/chart/darnell-bf-easy.cht.h"
};
CHART(darnell_bf_normal) = {
	#include "iso/chart/darnell-bf-normal.cht.h"
};
CHART(darnell_bf_hard)   = {
	#include "iso/chart/darnell-bf-hard.cht.h"
};

//Characters
#include "character/bf.c"
#include "character/gf.c"
static fixed_t Char_GF_GetParallax(Char_GF *this)
{
	(void)this;
	return FIXED_UNIT;
}

#else

CHART(darnell_easy)      = {
	#include "iso/chart/darnell-easy.cht.h"
};
CHART(darnell_normal)    = {
	#include "iso/chart/darnell-normal.cht.h"
};
CHART(darnell_hard)      = {
	#include "iso/chart/darnell-hard.cht.h"
};
CHART(darnell_erect)     = {
	#include "iso/chart/darnell-erect-erect.cht.h"
};
CHART(darnell_nightmare) = {
	#include "iso/chart/darnell-erect-nightmare.cht.h"
};
CHART(darnell_viz)       = {
	#include "iso/chart/darnell.viz.h"
};
CHART(darnell_erect_viz) = {
	#include "iso/chart/darnell-erect.viz.h"
};

//Characters
#include "character/picop.c"
#include "character/nene.c"

#endif

#include "character/darnell.c"

//Street backdrop, made by tools/fnfimport/streets.py
#include "iso/weekend1/streets.h"
#include "iso/weekend1/streetse.h"

typedef struct
{
	RECT_FIXED sky, road, fg; //w is for each page
} Streets;

static const Streets weekend1_streets[2] = {
	{STREETS_SKY,  STREETS_ROAD,  STREETS_FG},  //Easy, Normal and Hard
	{STREETSE_SKY, STREETSE_ROAD, STREETSE_FG}, //Erect, Nightmare and BF mix
};

static Gfx_Tex weekend1_tex_sky;
static Gfx_Tex weekend1_tex_road[2];
static Gfx_Tex weekend1_tex_fg[2];

//Weekend 1 functions
static void Weekend1_Load(void)
{
	//Load assets
	IO_Data overlay_data;
	Gfx_Tex *texs[] = {
		&stage.tex_hud0,
		&stage.tex_hud1,
		&weekend1_tex_sky,
		&weekend1_tex_road[0],
		&weekend1_tex_road[1],
		&weekend1_tex_fg[0],
		&weekend1_tex_fg[1],
	};
	for (size_t i = 0; i < COUNT_OF(texs); i++)
	{
		Gfx_LoadTex(texs[i], overlay_data = Overlay_DataRead(), 0);
		Mem_Free(overlay_data);
	}
	
	//Load characters
	#ifdef WEEKEND1_BF
		stage.player = Char_BF_New(FIXED_DEC(174,1), FIXED_DEC(32,1));
		stage.player->focus_x = FIXED_DEC(-92,1);
		stage.player->focus_y = FIXED_DEC(-76,1);
		stage.player->focus_zoom = FIXED_DEC(77,100);
		stage.gf = Char_GF_New(FIXED_DEC(0,1), FIXED_DEC(-60,1));
	#else
		stage.player = Char_PicoP_New(FIXED_DEC(174,1), FIXED_DEC(32,1));
		stage.gf = Char_Nene_New(0, 0, (const u32*)(stage.stage_id == StageId_W1_1Erect ? darnell_erect_viz : darnell_viz));
	#endif
	stage.opponent = Char_Darnell_New(FIXED_DEC(-133,1), FIXED_DEC(52,1));
}

static void Weekend1_DrawLayer(Gfx_Tex *tex, u8 pages, const RECT_FIXED *box, fixed_t scroll)
{
	static const RECT src = {0, 0, 255, 255};
	RECT_FIXED dst = {
		box->x - FIXED_MUL(stage.camera.x, scroll),
		box->y - FIXED_MUL(stage.camera.y, scroll),
		box->w,
		box->h
	};
	for (; pages != 0; pages--, tex++)
	{
		if (FIXED_MUL(dst.x, stage.camera.bzoom) < FIXED_DEC(SCREEN_WIDTH2,1) &&
		    FIXED_MUL(dst.x + dst.w, stage.camera.bzoom) > FIXED_DEC(-SCREEN_WIDTH2,1))
			Stage_DrawTex(tex, &src, &dst, stage.camera.bzoom);
		dst.x += dst.w;
	}
}

static void Weekend1_DrawBG(void)
{
	//Draw street, front to back
	const Streets *streets = &weekend1_streets[stage.stage_id != StageId_W1_1];
	Weekend1_DrawLayer(weekend1_tex_fg, 2, &streets->fg, FIXED_UNIT);
	Weekend1_DrawLayer(weekend1_tex_road, 2, &streets->road, FIXED_DEC(8,10));
	Weekend1_DrawLayer(&weekend1_tex_sky, 1, &streets->sky, FIXED_DEC(2,10));
}

static IO_Data Weekend1_GetChart(void)
{
	#ifdef WEEKEND1_BF
		static u8 * const charts[] = {darnell_bf_easy, darnell_bf_normal, darnell_bf_hard};
		return (IO_Data)charts[stage.stage_diff];
	#else
		static u8 * const charts[] = {darnell_easy, darnell_normal, darnell_hard, darnell_erect, darnell_nightmare};
		return (IO_Data)charts[stage.stage_diff];
	#endif
}

static boolean Weekend1_LoadScreen(void)
{
	return false;
}

static boolean Weekend1_NextStage(void)
{
	return false;
}

#ifdef WEEKEND1_BF
void Weekend1B_SetPtr(void)
#else
void Weekend1_SetPtr(void)
#endif
{
	//Set pointers
	stageoverlay_load = Weekend1_Load;
	stageoverlay_tick = NULL;
	stageoverlay_drawbg = Weekend1_DrawBG;
	stageoverlay_drawmd = NULL;
	stageoverlay_drawfg = NULL;
	stageoverlay_free = NULL;
	stageoverlay_getchart = Weekend1_GetChart;
	stageoverlay_loadscreen = Weekend1_LoadScreen;
	stageoverlay_nextstage = Weekend1_NextStage;
}
