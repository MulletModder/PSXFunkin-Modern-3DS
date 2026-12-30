/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

/*
  Freeplay and character select, laid out like the current version of the game.
  All textures and characters come from tools/fnfimport/freeplayui.py
*/

#include "freeplay.h"

#include "boot/main.h"
#include "boot/mem.h"
#include "boot/timer.h"
#include "boot/audio.h"
#include "boot/pad.h"
#include "boot/font.h"
#include "boot/trans.h"
#include "boot/loadscr.h"
#include "boot/mutil.h"
#include "boot/modchar.h"
#include "menu/menu.h"

//Song list
#define MODERN_NONE 0xFF //Tutorial isn't stage 0

static const struct
{
	const char *text;
	u8 icon;
	u8 stage[2][2]; //Boyfriend and Pico: Easy to Hard, Erect and Nightmare
} songs[] = {
	#include "menu/songlist.h"
};

//Players
enum { Player_BF, Player_Pico, Player_Max };

static const struct
{
	const char *name;
	const char *text[3];   //Behind the DJ
	u8 card[3], line[3];   //Colours
	u8 cell;               //Place in character select
} players[Player_Max] = {
	{"BOYFRIEND", {"BOYFRIEND   ", "HOT BLOODED IN MORE WAYS THAN ONE   ", "PROTECT YO NUTS   "}, {255, 216, 99}, {254, 190, 0}, 4},
	{"PICO", {"PICO   ", "GOD DAMN HE DOWN ON THE NUT   ", "ZEBOIM DAMN IMA NUT   "}, {152, 162, 243}, {112, 124, 214}, 3},
};

//State
typedef enum { Page_Freeplay, Page_Select } Page;
typedef enum { Next_None, Next_Page, Next_Stage, Next_Menu } Next;
enum { Char_BF, Char_Pico, Char_Locked, Char_GF, Char_Nene, Char_DJBF, Char_DJPico, Char_Max };

static struct
{
	Page page;
	Next next;
	fixed_t wait; //Until the transition starts, 0 if there is none
	u16 step;
	
	//Freeplay
	u8 list[COUNT_OF(songs)], count;
	u8 select, diff;
	fixed_t scroll, text_scroll;
	
	//Character select
	u8 cell, last_cell;
	fixed_t cursor_x, cursor_y;
	boolean chosen;
	fixed_t deny;
	
	//Assets
	Gfx_Tex tex_sback[2], tex_sui, tex_back[Player_Max][2], tex_ui;
	FontData font_bold, font_arial;
	ModChar *chars[Char_Max];
} fp;

#define PLAYER (freeplay_state.player)

//Characters
static void Freeplay_SetChar(u8 i, u8 anim)
{
	//Characters share textures, so the frame has to be loaded again
	fp.chars[i]->frame = -1;
	fp.chars[i]->character.set_anim(&fp.chars[i]->character, ModChar_Has(fp.chars[i], anim) ? anim : CharAnim_Idle);
}

static void Freeplay_DrawChar(u8 i, boolean loop)
{
	ModChar *this = fp.chars[i];
	Animatable *anim = &this->character.animatable;
	if (loop && Animatable_Ended(anim) && (anim->anim != CharAnim_Idle || (fp.step & 7) == 0))
		this->character.set_anim(&this->character, CharAnim_Idle);
	ModChar_Animate(this);
	ModChar_Draw(this, FIXED_DEC(-SCREEN_WIDTH2,1), FIXED_DEC(-SCREEN_HEIGHT2,1), FIXED_UNIT, 0x80, 0x80, 0x80);
}

static void Freeplay_DrawBack(Gfx_Tex *tex)
{
	static const RECT src0 = {0, 0, 256, 240}, src1 = {0, 0, 64, 240};
	Gfx_BlitTex(&tex[0], &src0, 0, 0);
	Gfx_BlitTex(&tex[1], &src1, 256, 0);
}

//Changing to something else
static boolean Freeplay_Idle(void)
{
	return fp.next == Next_None && Trans_Idle();
}

static void Freeplay_Go(Next next, fixed_t wait)
{
	fp.next = next;
	fp.wait = wait;
	if (wait == 0)
		Trans_Start();
}

//Freeplay
static u8 Freeplay_Diffs(void)
{
	//Difficulties of the selected song, one bit for each
	const u8 *stage = songs[fp.list[fp.select]].stage[PLAYER];
	return ((stage[0] != MODERN_NONE) ? 0x07 : 0) | ((stage[1] != MODERN_NONE) ? 0x18 : 0);
}

static u8 Freeplay_Diff(void)
{
	//The closest difficulty that the song has
	u8 diffs = Freeplay_Diffs(), diff = fp.diff;
	if (diffs & (1 << diff))
		return diff;
	return (diffs & 0x07) ? StageDiff_Hard : StageDiff_Erect;
}

static void Freeplay_Music(void)
{
	//Each page has its own music
	Audio_LoadMus((fp.page == Page_Select) ? "\\MENU\\SELECT.MUS;1" : "\\MENU\\MENU.MUS;1");
	Audio_PlayMus(true);
	Audio_SetVolume(0, 0x3FFF, 0x0000);
	Audio_SetVolume(1, 0x0000, 0x3FFF);
}

static void Freeplay_Enter(void)
{
	//Get this character's songs
	fp.count = 0;
	fp.select = 0;
	for (u8 i = 0; i < COUNT_OF(songs); i++)
	{
		if (songs[i].stage[PLAYER][0] == MODERN_NONE && songs[i].stage[PLAYER][1] == MODERN_NONE)
			continue;
		if (i == freeplay_state.song)
			fp.select = fp.count;
		fp.list[fp.count++] = i;
	}
	fp.diff = freeplay_state.diff;
	fp.scroll = FIXED_DEC(fp.select, 1) - FIXED_DEC(6,1);
	Freeplay_SetChar(Char_DJBF + PLAYER, ModAnim_Slidein);
}

static void Freeplay_TickSongs(void)
{
	const u8 r = players[PLAYER].line[0], g = players[PLAYER].line[1], b = players[PLAYER].line[2];
	
	//Handle input
	if (Freeplay_Idle())
	{
		if (pad_state.press & PAD_UP)
			fp.select = (fp.select == 0) ? (fp.count - 1) : (fp.select - 1);
		if (pad_state.press & PAD_DOWN)
			fp.select = (fp.select == fp.count - 1) ? 0 : (fp.select + 1);
		if (pad_state.press & (PAD_LEFT | PAD_RIGHT))
		{
			u8 diffs = Freeplay_Diffs(), diff = Freeplay_Diff();
			do
			{
				if (pad_state.press & PAD_LEFT)
					diff = (diff == 0) ? (StageDiff_Max - 1) : (diff - 1);
				else
					diff = (diff == StageDiff_Max - 1) ? 0 : (diff + 1);
			} while (!(diffs & (1 << diff)));
			fp.diff = diff;
		}
		
		if (pad_state.press & (PAD_START | PAD_CROSS))
		{
			Freeplay_SetChar(Char_DJBF + PLAYER, ModAnim_Confirm);
			Freeplay_Go(Next_Stage, FIXED_DEC(12,10));
		}
		else if (pad_state.press & (PAD_TRIANGLE | PAD_SELECT))
		{
			Freeplay_SetChar(Char_DJBF + PLAYER, ModAnim_Slideout);
			Freeplay_Go(Next_Page, FIXED_DEC(8,10));
		}
		else if (pad_state.press & PAD_CIRCLE)
		{
			Freeplay_Go(Next_Menu, 0);
		}
		freeplay_state.song = fp.list[fp.select];
		freeplay_state.diff = fp.diff;
	}
	
	//Draw header
	fp.font_arial.draw(&fp.font_arial, "FREEPLAY", 8, 8, FontAlign_Left);
	if (animf_count & 0x20)
		fp.font_arial.draw(&fp.font_arial, "Triangle: change character", SCREEN_WIDTH - 8, 8, FontAlign_Right);
	else
		fp.font_arial.draw(&fp.font_arial, players[PLAYER].name, SCREEN_WIDTH - 8, 8, FontAlign_Right);
	
	//Draw difficulty
	u8 diff = Freeplay_Diff();
	RECT diff_src = {(diff % 3) * 80, 56 + (diff / 3) * 26, 76, 25};
	Gfx_BlitTex(&fp.tex_ui, &diff_src, 18, 34);
	RECT arrow_src = {160 + PLAYER * 28, 83, 12, 22};
	Gfx_BlitTex(&fp.tex_ui, &arrow_src, (pad_state.held & PAD_LEFT) ? 2 : 4, 36);
	arrow_src.x += 14;
	Gfx_BlitTex(&fp.tex_ui, &arrow_src, (pad_state.held & PAD_RIGHT) ? 98 : 96, 36);
	
	//Draw songs
	fp.scroll += (FIXED_DEC(fp.select, 1) - fp.scroll) >> 3;
	for (u8 i = 0; i < fp.count; i++)
	{
		fixed_t d = FIXED_DEC(i, 1) - fp.scroll;
		s32 y = 112 + ((d * 31) >> FIXED_SHIFT);
		if (y < 2 || y > SCREEN_HEIGHT)
			continue;
		s32 x = 138 + ((MUtil_Sin((u8)((d * 41) >> FIXED_SHIFT)) * 14) >> 8);
		
		boolean selected = i == fp.select;
		if (selected && fp.next == Next_Stage && (animf_count & 4))
			selected = false; //Flash when chosen
		u8 col = selected ? 0x80 : 0x58;
		
		const u8 song = fp.list[i];
		fp.font_arial.draw_col(&fp.font_arial, songs[song].text, x + 32, y + 7, FontAlign_Left, col, col, col);
		RECT icon_src = {songs[song].icon * 21, 110, 20, 16};
		Gfx_BlitTexCol(&fp.tex_ui, &icon_src, x + 9, y + 4, col, col, col);
		RECT capsule_src = {selected ? 0 : 128, PLAYER * 28, 124, 28};
		RECT capsule_dst = {x, y, 170, 28};
		Gfx_DrawTex(&fp.tex_ui, &capsule_src, &capsule_dst);
	}
	
	//Draw header's back
	RECT head = {0, 0, SCREEN_WIDTH, 28};
	Gfx_DrawRect(&head, 0, 0, 0);
	
	//Draw DJ and background
	Freeplay_DrawChar(Char_DJBF + PLAYER, fp.next == Next_None);
	Freeplay_DrawBack(fp.tex_back[PLAYER]);
	
	//Draw text on the card
	fp.text_scroll += timer_dt * 24;
	for (u8 i = 0; i < 5; i++)
	{
		const char *text = players[PLAYER].text[(i + 1) % 3];
		s32 w = fp.font_arial.get_width(&fp.font_arial, text);
		s32 x = ((fp.text_scroll * (1 + (i % 3))) >> (FIXED_SHIFT + 1)) % w;
		x = (i & 1) ? -x : (x - w);
		for (; x < 146; x += w)
		{
			if (i & 1)
				fp.font_arial.draw_col(&fp.font_arial, text, x, 66 + i * 20, FontAlign_Left, 0x80, 0x80, 0x80);
			else
				fp.font_arial.draw_col(&fp.font_arial, text, x, 66 + i * 20, FontAlign_Left, r >> 1, g >> 1, b >> 1);
		}
	}
	
	//Draw card
	RECT line = {0, 176, 150, 26};
	Gfx_DrawRect(&line, r, g, b);
	RECT card = {0, 0, 150, SCREEN_HEIGHT};
	Gfx_DrawRect(&card, players[PLAYER].card[0], players[PLAYER].card[1], players[PLAYER].card[2]);
}

//Character select
static u8 Select_Player(u8 cell)
{
	for (u8 i = 0; i < Player_Max; i++)
		if (players[i].cell == cell)
			return i;
	return Player_Max;
}

#define CELL_X(i) (156 + ((i) % 3 - 1) * 28)
#define CELL_Y(i) (108 + ((i) / 3 - 1) * 28)

static void Select_Show(u8 anim)
{
	u8 player = Select_Player(fp.cell);
	Freeplay_SetChar(Char_BF + player, anim);
	if (player != Player_Max)
		Freeplay_SetChar(Char_GF + player, (anim == ModAnim_Slidein) ? CharAnim_Idle : anim);
}

static void Select_Enter(void)
{
	fp.cell = players[PLAYER].cell;
	fp.chosen = false;
	fp.deny = 0;
	fp.cursor_x = FIXED_DEC(CELL_X(fp.cell),1);
	fp.cursor_y = FIXED_DEC(CELL_Y(fp.cell),1);
	Select_Show(ModAnim_Slidein);
}

static void Select_Tick(void)
{
	u8 player = Select_Player(fp.cell);
	
	//Handle input
	if (Trans_Idle())
	{
		if (fp.chosen)
		{
			//Changed their mind
			if (pad_state.press & PAD_CIRCLE)
			{
				fp.chosen = false;
				fp.next = Next_None;
				fp.wait = 0;
				Select_Show(ModAnim_Deselect);
			}
		}
		else if (fp.next == Next_None)
		{
			u8 x = fp.cell % 3, y = fp.cell / 3;
			if (pad_state.press & PAD_LEFT)
				x = (x == 0) ? 2 : (x - 1);
			if (pad_state.press & PAD_RIGHT)
				x = (x == 2) ? 0 : (x + 1);
			if (pad_state.press & PAD_UP)
				y = (y == 0) ? 2 : (y - 1);
			if (pad_state.press & PAD_DOWN)
				y = (y == 2) ? 0 : (y + 1);
			
			if (x + y * 3 != fp.cell)
			{
				fp.cell = x + y * 3;
				fp.deny = 0;
				player = Select_Player(fp.cell);
				Select_Show(ModAnim_Slidein);
			}
			else if (pad_state.press & (PAD_START | PAD_CROSS))
			{
				if (player != Player_Max)
				{
					PLAYER = player;
					fp.chosen = true;
					Freeplay_Go(Next_Page, FIXED_DEC(15,10));
				}
				else
				{
					fp.deny = FIXED_DEC(4,10);
				}
				Select_Show(ModAnim_Confirm);
			}
			else if (pad_state.press & PAD_CIRCLE)
			{
				Freeplay_Go(Next_Page, 0);
			}
		}
	}
	
	//Draw nametag
	if (player == Player_BF)
	{
		static const RECT tag_src = {100, 108, 126, 41};
		Gfx_BlitTex(&fp.tex_sui, &tag_src, 252 - 63, 55 - 20);
	}
	else if (player == Player_Pico)
	{
		static const RECT tag_src = {100, 70, 71, 36};
		Gfx_BlitTex(&fp.tex_sui, &tag_src, 252 - 35, 55 - 18);
	}
	else
	{
		static const RECT tag_src = {172, 70, 55, 32};
		Gfx_BlitTex(&fp.tex_sui, &tag_src, 252 - 27, 55 - 16);
	}
	
	//Draw cursor
	fp.cursor_x += (FIXED_DEC(CELL_X(fp.cell),1) - fp.cursor_x) >> 2;
	fp.cursor_y += (FIXED_DEC(CELL_Y(fp.cell),1) - fp.cursor_y) >> 2;
	if (fp.deny > 0)
		fp.deny -= timer_dt;
	RECT cursor_src = {100, 40, 31, 28};
	u8 cr = 0xFF, cg = 0xFF, cb = 0x00;
	if (fp.chosen)
		cursor_src.x += 32;
	else if (fp.deny > 0)
		cursor_src.x += 64;
	else if (animf_count & 0x10)
		cb = 0x40, cg = 0xA0;
	Gfx_BlitTexCol(&fp.tex_sui, &cursor_src, (fp.cursor_x >> FIXED_SHIFT) - 15, (fp.cursor_y >> FIXED_SHIFT) - 14, cr >> 1, cg >> 1, cb >> 1);
	
	//Draw icons
	static const RECT icon_src[Player_Max][2] = {
		{{100, 0, 27, 18}, {100, 20, 21, 14}},
		{{132, 0, 21, 19}, {132, 20, 16, 14}},
	};
	for (u8 i = 0; i < 9; i++)
	{
		static const RECT lock_src = {168, 0, 16, 18};
		u8 j = Select_Player(i);
		const RECT *src = (j == Player_Max) ? &lock_src : &icon_src[j][i != fp.cell];
		u8 bob = (i == fp.cell && fp.chosen && (animf_count & 4)) ? 2 : 0;
		Gfx_BlitTex(&fp.tex_sui, src, CELL_X(i) - (src->w >> 1), CELL_Y(i) - (src->h >> 1) - bob);
	}
	
	//Draw frame around the icons
	static const RECT frame_src = {0, 0, 100, 158};
	Gfx_BlitTex(&fp.tex_sui, &frame_src, 106, 27);
	
	//Draw characters
	Freeplay_DrawChar(Char_BF + player, !fp.chosen);
	if (player != Player_Max)
		Freeplay_DrawChar(Char_GF + player, !fp.chosen);
	Freeplay_DrawBack(fp.tex_sback);
}

//Freeplay functions
static void Freeplay_ReadTex(Gfx_Tex *tex)
{
	IO_Data data = Overlay_DataRead();
	Gfx_LoadTex(tex, data, 0);
	Mem_Free(data);
}

void Freeplay_Load2(void)
{
	IO_Data data;
	memset(&fp, 0, sizeof(fp));
	
	//Load textures
	Freeplay_ReadTex(&fp.tex_sback[0]);
	Freeplay_ReadTex(&fp.tex_sback[1]);
	Freeplay_ReadTex(&fp.tex_sui);
	for (u8 i = 0; i < Player_Max; i++)
	{
		Freeplay_ReadTex(&fp.tex_back[i][0]);
		Freeplay_ReadTex(&fp.tex_back[i][1]);
	}
	Freeplay_ReadTex(&fp.tex_ui);
	FontData_Bold(&fp.font_bold, data = Overlay_DataRead()); Mem_Free(data);
	FontData_Arial(&fp.font_arial, data = Overlay_DataRead()); Mem_Free(data);
	
	//Load characters
	const ModChr *chr[Char_Max];
	u32 raw = 0;
	for (u8 i = 0; i < Char_Max; i++)
	{
		chr[i] = (const ModChr*)Overlay_DataRead();
		if (chr[i] == NULL)
		{
			sprintf(error_msg, "[Freeplay_Load2] Out of memory");
			ErrorLock();
		}
		if (chr[i]->raw > raw)
			raw = chr[i]->raw;
	}
	ModChar_SetBuffer(Mem_Alloc(raw), raw);
	for (u8 i = 0; i < Char_Max; i++)
		fp.chars[i] = ModChar_New(chr[i], 0);
	
	//Start in Freeplay
	stage.song_step = 0;
	stage.flag = 0;
	Gfx_SetClear(0, 0, 0);
	Trans_Clear();
	Freeplay_Enter();
	
	//Play menu music
	Freeplay_Music();
}

void Freeplay_Tick(void)
{
	//Get song position
	fp.step = Audio_GetTime() / ((fp.page == Page_Select) ? FIXED_DEC(15, 90) : FIXED_DEC(15, 102));
	
	//Start transition once the characters are done
	if (fp.wait > 0 && (fp.wait -= timer_dt) <= 0)
	{
		fp.wait = 0;
		Trans_Start();
	}
	
	if (Trans_Tick())
	{
		Next next = fp.next;
		fp.next = Next_None;
		switch (next)
		{
			case Next_Page:
				if ((fp.page ^= 1) == Page_Select)
					Select_Enter();
				else
					Freeplay_Enter();
				Freeplay_Music();
				break;
			case Next_Stage:
			{
				u8 diff = Freeplay_Diff();
				Stage_LoadScr(songs[fp.list[fp.select]].stage[PLAYER][diff >= StageDiff_Erect], diff, false);
				return;
			}
			case Next_Menu:
				Menu_LoadLater(MenuPage_Main);
				return;
			default:
				break;
		}
	}
	
	if (fp.page == Page_Select)
		Select_Tick();
	else
		Freeplay_TickSongs();
}
