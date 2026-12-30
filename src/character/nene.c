/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

//Nene, and the A-Bot speaker she sits on (Weekend 1 and Pico mixes)

#include "sheetchar.h"
#include "iso/nene/frames.h"

static const u8 char_nene_arc[] __attribute__((aligned(4))) = {
	#include "iso/nene/main.arc.h"
};
static const u8 char_nene_abot[] __attribute__((aligned(4))) = {
	#include "iso/nene/abot.tim.h"
};

static const CharFrame char_nene_frame[] = {
	NENE_FRAMES
};

#define NENE_DANCE(b) {1, (const u8[]){(b), (b), (b)+1, (b)+1, (b)+2, (b)+2, (b)+2, (b)+3, (b)+3, (b)+3, (b)+3, (b)+3, (b)+4, ASCR_BACK, 1}}
static const Animation char_nene_anim[CharAnim_Max] = {
	{0, (const u8[]){ASCR_CHGANI, CharAnim_LeftAlt}}, //CharAnim_Idle
	NENE_DANCE(Nene_l0),                              //CharAnim_Left
	NENE_DANCE(Nene_l0),                              //CharAnim_LeftAlt
	{3, (const u8[]){Nene_s0, Nene_s1, Nene_s2, Nene_s3, ASCR_BACK, 2}}, //CharAnim_Down
	{3, (const u8[]){Nene_s0, Nene_s1, Nene_s2, Nene_s3, ASCR_BACK, 2}}, //CharAnim_DownAlt
	{3, (const u8[]){Nene_c0, Nene_c1, Nene_c2, Nene_c3, ASCR_BACK, 1}}, //CharAnim_Up
	{3, (const u8[]){Nene_c0, Nene_c1, Nene_c2, Nene_c3, ASCR_BACK, 1}}, //CharAnim_UpAlt
	NENE_DANCE(Nene_r0),                              //CharAnim_Right
	NENE_DANCE(Nene_r0),                              //CharAnim_RightAlt
};

static Gfx_Tex nene_tex_abot;
static fixed_t nene_bump;
static u16 nene_combo;
static const u32 *nene_viz; //Bar heights for every step of the song, from tools/fnfimport/viz.py

static void Nene_DrawABot(const RECT *src, fixed_t x, fixed_t y)
{
	RECT_FIXED dst = {
		x - stage.camera.x,
		y - stage.camera.y,
		src->w << FIXED_SHIFT,
		src->h << FIXED_SHIFT
	};
	Stage_DrawTex(&nene_tex_abot, src, &dst, stage.camera.bzoom);
}

static void Char_Nene_Tick(Character *character)
{
	SheetChar *this = (SheetChar*)character;
	
	//Cheer when the player reaches a combo of 50, 100...
	u16 combo = stage.player_state[0].combo;
	if (combo != nene_combo && combo != 0 && (combo % 50) == 0)
	{
		character->set_anim(character, CharAnim_UpAlt);
		this->hold_step = stage.song_step + 8;
	}
	nene_combo = combo;
	if (character->animatable.anim == CharAnim_DownAlt && this->hold_step < -0x4000)
		this->hold_step = stage.song_step + 12;
	
	//Dance to the beat
	if ((stage.flag & STAGE_FLAG_JUST_STEP) && (stage.song_step % stage.gf_speed) == 0)
	{
		if (stage.song_step >= this->hold_step)
			character->set_anim(character, (character->animatable.anim == CharAnim_LeftAlt) ? CharAnim_RightAlt : CharAnim_LeftAlt);
		nene_bump = FIXED_DEC(3,24);
	}
	
	//Animate and draw
	Animatable_Animate(&character->animatable, (void*)this, SheetChar_SetFrame);
	Character_Draw(character, &this->tex, &char_nene_frame[this->frame]);
	
	//Draw A-Bot
	fixed_t x = character->x - FIXED_DEC(101,1);
	fixed_t y = character->y - FIXED_DEC(18,1);
	
	//Pupils look at who's singing
	static const RECT pupil_src[2] = {{121, 189, 7, 6}, {135, 185, 12, 8}};
	fixed_t look = (stage.cur_section->flag & SECTION_FLAG_OPPFOCUS) ? 0 : FIXED_DEC(2,1);
	Nene_DrawABot(&pupil_src[0], x + FIXED_DEC(13,1) + look, y + FIXED_DEC(65,1));
	Nene_DrawABot(&pupil_src[1], x + FIXED_DEC(24,1) + look, y + FIXED_DEC(63,1));
	
	//Bars follow the music
	if (nene_viz != NULL && stage.song_step >= 0 && (u32)stage.song_step < nene_viz[0])
	{
		static const u8 bar_x[8] = {0, 15, 29, 46, 59, 72, 85, 103};
		u32 viz = nene_viz[1 + stage.song_step];
		for (int i = 0; i < 7; i++, viz >>= 3)
		{
			u8 h = (viz & 7) * 9;
			if (h == 0)
				continue;
			RECT bar_src = {bar_x[i], 238 - h, bar_x[i + 1] - bar_x[i], h};
			Nene_DrawABot(&bar_src, x + FIXED_DEC(50 + bar_x[i],1), y + FIXED_DEC(18 + 54 - h,1));
		}
	}
	
	//Body
	RECT body_src = {0, 0, 204, 91};
	if (nene_bump > 0)
	{
		nene_bump -= timer_dt;
		body_src.y = 91;
	}
	Nene_DrawABot(&body_src, x, y);
}

static void Char_Nene_SetAnim(Character *character, u8 anim)
{
	((SheetChar*)character)->hold_step = -0x8000;
	Animatable_SetAnim(&character->animatable, anim);
}

static Character *Char_Nene_New(fixed_t x, fixed_t y, const u32 *viz)
{
	SheetChar *this = SheetChar_New(x, y, char_nene_arc, char_nene_frame, char_nene_anim);
	this->character.tick = Char_Nene_Tick;
	this->character.set_anim = Char_Nene_SetAnim;
	
	this->character.health_i = 1;
	this->character.focus_x = 0;
	this->character.focus_y = FIXED_DEC(-40,1);
	this->character.focus_zoom = FIXED_DEC(1,1);
	
	Gfx_LoadTex(&nene_tex_abot, (IO_Data)char_nene_abot, 0);
	nene_viz = viz;
	nene_bump = 0;
	nene_combo = 0;
	return (Character*)this;
}
