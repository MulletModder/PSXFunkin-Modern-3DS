/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

/*
  The pause menu, laid out like the current version of the game.
  The last frame of the stage stays on the screen (see Gfx_Hold), and the
  song is held in place while the pause music plays (see Audio_Pause).
*/

#include "pause.h"

#include "stage.h"
#include "audio.h"
#include "font.h"
#include "io.h"
#include "mem.h"
#include "pad.h"
#include "timer.h"
#include "trans.h"
#include "mutil.h"
#include "freeplay/freeplay.h"

//Songs, the same list as Freeplay
#define MODERN_NONE 0xFF

typedef struct
{
	const char *text;
	u8 icon;
	u8 stage[2][2]; //Boyfriend and Pico: Easy to Hard, Erect and Nightmare
} PauseSong;

static const PauseSong songs[] = {
	#include "menu/songlist.h"
};

static const char *const diff_names[StageDiff_Max] = {"EASY", "NORMAL", "HARD", "ERECT", "NIGHTMARE"};

//Pause state
enum { Item_Resume, Item_Restart, Item_Diff, Item_Practice, Item_Exit, Item_Max };
enum { Item_Back = StageDiff_Max };

static struct
{
	boolean active, leaving, diffs;
	u8 items[6], count, select;
	fixed_t scroll;
	u16 fade;
	
	const PauseSong *song;
	u8 player;
	
	//Kept until another song starts
	boolean practice;
	u8 last;
	u16 deaths;
	
	CdlFILE mus;
	FontData font_bold, font_arial;
} pause;

static void Pause_FindSong(void)
{
	pause.song = NULL;
	pause.player = 0;
	for (u8 i = 0; i < COUNT_OF(songs); i++)
	{
		for (u8 j = 0; j < 4; j++)
		{
			if (songs[i].stage[j >> 1][j & 1] != stage.stage_id)
				continue;
			pause.song = &songs[i];
			pause.player = j >> 1;
			return;
		}
	}
}

static boolean Pause_IsPixel(void)
{
	return (stage.stage_id >= StageId_6_1 && stage.stage_id <= StageId_6_3) ||
	       (stage.stage_id >= StageId_M_W6E_senpai && stage.stage_id <= StageId_M_W6PR_roses);
}

static void Pause_Items(boolean diffs)
{
	pause.diffs = diffs;
	pause.count = 0;
	pause.select = 0;
	pause.scroll = 0;
	if (diffs)
	{
		for (u8 i = 0; i < StageDiff_Max; i++)
		{
			if (pause.song->stage[pause.player][i >= StageDiff_Erect] == MODERN_NONE)
				continue;
			if (i == stage.stage_diff)
				pause.select = pause.count;
			pause.items[pause.count++] = i;
		}
		pause.items[pause.count++] = Item_Back;
	}
	else
	{
		for (u8 i = 0; i < Item_Max; i++)
		{
			if (i == Item_Diff && pause.song == NULL)
				continue;
			if (i == Item_Practice && (pause.practice || stage.mode >= StageMode_2P))
				continue;
			pause.items[pause.count++] = i;
		}
	}
}

void Pause_Load(void)
{
	pause.active = false;
	if (pause.last != stage.stage_id)
	{
		pause.last = stage.stage_id;
		pause.practice = false;
		pause.deaths = 0;
	}
	Pause_FindSong();
	
	//Put the fonts where no stage has anything
	boolean pixel = Pause_IsPixel();
	IO_Data data = IO_Read("\\PAUSE\\FONT.BIN;1");
	TIM_IMAGE tim;
	
	GetTimInfo((u32*)data, &tim);
	tim.prect->x = pixel ? 320 : 384;
	tim.prect->y = pixel ? 405 : 0;
	tim.prect->h = 64; //Capitals only
	FontData_Bold(&pause.font_bold, data);
	pause.font_bold.v = pixel ? (405 - 256) : 0;
	
	IO_Data arial = data + (0x4000 >> 2);
	GetTimInfo((u32*)arial, &tim);
	tim.prect->x = 384;
	tim.prect->y = pixel ? 405 : 128;
	FontData_Arial(&pause.font_arial, arial);
	pause.font_arial.v = pixel ? (405 - 256) : 128;
	Mem_Free(data);
	
	//Find the music now, there is no time for it while pausing
	IO_FindFile(&pause.mus, pixel ? "\\PAUSE\\PIXEL.MUS;1" : (pause.player ? "\\PAUSE\\PICO.MUS;1" : "\\PAUSE\\BF.MUS;1"));
}

void Pause_Died(void)
{
	pause.deaths++;
}

boolean Pause_Active(void)
{
	return pause.active;
}

boolean Pause_Practice(void)
{
	return pause.practice;
}

void Pause_Start(void)
{
	Pause_FindSong();
	Pause_Items(false);
	pause.active = true;
	pause.leaving = false;
	pause.fade = 0;
	Gfx_Hold(true);
	Audio_Pause(&pause.mus);
	pad_state.press = 0;
}

void Pause_Leave(void)
{
	if (!pause.active)
		return;
	pause.active = false;
	Audio_StopMus();
	Gfx_Hold(false);
}

static void Pause_Resume(void)
{
	Audio_Resume();
	Gfx_Hold(false);
	pause.active = false;
	
	//Don't play a note with the button that was used here
	pad_state.press = 0;
}

static void Pause_Go(StageTrans trans)
{
	pause.leaving = true;
	stage.trans = trans;
	Trans_Start();
}

static void Pause_Choose(u8 item)
{
	if (pause.diffs)
	{
		if (item == Item_Back)
		{
			Pause_Items(false);
			return;
		}
		stage.stage_diff = item;
		stage.stage_id = pause.song->stage[pause.player][item >= StageDiff_Erect];
		freeplay_state.diff = item;
		Pause_Go(StageTrans_Reload);
		return;
	}
	switch (item)
	{
		case Item_Resume:
			Pause_Resume();
			break;
		case Item_Restart:
			Pause_Go(StageTrans_Reload);
			break;
		case Item_Diff:
			Pause_Items(true);
			break;
		case Item_Practice:
			pause.practice = true;
			Pause_Items(false);
			break;
		case Item_Exit:
			pause.last = 0xFF;
			Pause_Go(StageTrans_Menu);
			break;
	}
}

boolean Pause_Tick(void)
{
	if (!pause.active)
		return false;
	
	Audio_PauseTick();
	if (!pause.leaving)
	{
		if (pad_state.press & PAD_UP)
			pause.select = (pause.select == 0) ? (pause.count - 1) : (pause.select - 1);
		if (pad_state.press & PAD_DOWN)
			pause.select = (pause.select == pause.count - 1) ? 0 : (pause.select + 1);
		if (pad_state.press & (PAD_START | PAD_CROSS))
			Pause_Choose(pause.items[pause.select]);
		else if (pad_state.press & PAD_CIRCLE)
			Pause_Choose(pause.diffs ? Item_Back : Item_Resume);
		if (!pause.active)
			return false;
	}
	
	//Draw song information
	char text[32];
	s32 y = 8;
	if (pause.song != NULL)
	{
		pause.font_arial.draw(&pause.font_arial, pause.song->text, SCREEN_WIDTH - 10, y, FontAlign_Right);
		y += 14;
	}
	sprintf(text, "Difficulty: %s", diff_names[stage.stage_diff]);
	pause.font_arial.draw(&pause.font_arial, text, SCREEN_WIDTH - 10, y, FontAlign_Right);
	y += 14;
	sprintf(text, (pause.deaths == 1) ? "%d Blue Ball" : "%d Blue Balls", pause.deaths);
	pause.font_arial.draw(&pause.font_arial, text, SCREEN_WIDTH - 10, y, FontAlign_Right);
	y += 14;
	if (pause.practice)
		pause.font_arial.draw(&pause.font_arial, "PRACTICE MODE", SCREEN_WIDTH - 10, y, FontAlign_Right);
	
	//Draw items
	static const char *const item_names[Item_Max] = {"RESUME", "RESTART SONG", "CHANGE DIFFICULTY", "ENABLE PRACTICE MODE", "EXIT TO MENU"};
	pause.scroll += (FIXED_DEC(pause.select,1) - pause.scroll) >> 2;
	for (u8 i = 0; i < pause.count; i++)
	{
		const char *name = pause.diffs ? ((pause.items[i] == Item_Back) ? "BACK" : diff_names[pause.items[i]]) : item_names[pause.items[i]];
		fixed_t off = FIXED_DEC(i,1) - pause.scroll;
		u8 c = (i == pause.select) ? 0x80 : 0x50;
		pause.font_bold.draw_col(&pause.font_bold, name, 24 + ((off * 7) >> FIXED_SHIFT), 116 + ((off * 26) >> FIXED_SHIFT), FontAlign_Left, c, c, c);
	}
	
	//Darken the stage
	RECT screen = {0, 0, SCREEN_WIDTH, SCREEN_HEIGHT};
	if (pause.fade < 0x60)
	{
		pause.fade += 0x10;
		Gfx_BlendRect(&screen, pause.fade, pause.fade, pause.fade, 2);
	}
	else
	{
		Gfx_BlendRect(&screen, 0x10, 0x10, 0x10, 2);
		Gfx_BlendRect(&screen, 0, 0, 0, 0);
	}
	return true;
}
