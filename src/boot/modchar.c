/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#include "modchar.h"

#include "mem.h"
#include "main.h"
#include "lz4.h"

static void *modchar_buf;
static u32 modchar_bufsize;

void ModChar_SetBuffer(void *buffer, u32 size)
{
	modchar_buf = buffer;
	modchar_bufsize = size;
}

static void ModChar_SetFrame(void *user, u8 frame)
{
	ModChar *this = (ModChar*)user;
	if (frame == this->frame)
		return;
	this->frame = frame;
	
	if (Lz4_Unpack(this->data + this->frames[frame].data, modchar_buf, modchar_bufsize) == 0)
	{
		sprintf(error_msg, "[ModChar_SetFrame] Frame %d doesn't fit", frame);
		ErrorLock();
	}
	Gfx_LoadTex(&this->tex, (IO_Data)modchar_buf, 0);
}

boolean ModChar_Has(ModChar *this, u8 anim)
{
	return anim < ModAnim_Max && this->anims[anim].script != NULL;
}

static boolean ModChar_IsSing(u8 anim)
{
	return (anim >= CharAnim_Left && anim <= CharAnim_RightAlt) || (anim >= PlayerAnim_LeftMiss && anim <= PlayerAnim_RightMiss);
}

static void ModChar_SetAnim(Character *character, u8 anim)
{
	ModChar *this = (ModChar*)character;
	
	//Dancers go left and right
	if (anim == CharAnim_Idle && (this->chr->flags & MODCHAR_DANCER))
	{
		this->right ^= true;
		anim = this->right ? ModAnim_Danceright : ModAnim_Danceleft;
	}
	if (!ModChar_Has(this, anim))
		return;
	
	this->hold_step = -0x8000;
	Animatable_SetAnim(&character->animatable, anim);
	if (ModChar_IsSing(anim))
		character->sing_end = stage.note_scroll + (FIXED_DEC(12,1) << 2); //1 beat
}

void ModChar_Hold(ModChar *this, u8 anim, s16 steps)
{
	if (!ModChar_Has(this, anim))
		return;
	Animatable_SetAnim(&this->character.animatable, anim);
	this->hold_step = stage.song_step + steps;
}

void ModChar_Animate(ModChar *this)
{
	Animatable_Animate(&this->character.animatable, (void*)this, ModChar_SetFrame);
}

void ModChar_Draw(ModChar *this, fixed_t x, fixed_t y, fixed_t zoom, u8 r, u8 g, u8 b)
{
	if (this->frame < 0)
		return;
	const ModFrame *frame = &this->frames[this->frame];
	RECT src = {0, 0, frame->w, frame->h};
	RECT_FIXED dst = {
		x + ((fixed_t)frame->x << (FIXED_SHIFT - 2)),
		y + ((fixed_t)frame->y << (FIXED_SHIFT - 2)),
		(fixed_t)frame->dw << (FIXED_SHIFT - 2),
		(fixed_t)frame->dh << (FIXED_SHIFT - 2),
	};
	Stage_DrawTexCol(&this->tex, &src, &dst, zoom, r, g, b);
}

static void ModChar_Tick(Character *character)
{
	ModChar *this = (ModChar*)character;
	u8 anim = character->animatable.anim;
	
	if (stage.song_step >= this->hold_step)
	{
		boolean sing = ModChar_IsSing(anim);
		if (sing)
		{
			//Return to idle once done singing
			boolean held = this == (ModChar*)stage.player && (character->pad_held & (INPUT_LEFT | INPUT_DOWN | INPUT_UP | INPUT_RIGHT)) != 0 && anim <= CharAnim_RightAlt;
			if (!held && stage.note_scroll >= character->sing_end)
				character->set_anim(character, CharAnim_Idle);
		}
		else if (stage.flag & STAGE_FLAG_JUST_STEP)
		{
			//Dance to the beat
			if (this->chr->flags & MODCHAR_DANCER)
			{
				if ((stage.song_step % stage.gf_speed) == 0)
					character->set_anim(character, CharAnim_Idle);
			}
			else if ((stage.song_step & 0x7) == 0 && Animatable_Ended(&character->animatable))
			{
				character->set_anim(character, CharAnim_Idle);
			}
		}
	}
	
	//Animate and draw
	ModChar_Animate(this);
	ModChar_Draw(this, character->x - stage.camera.x, character->y - stage.camera.y, stage.camera.bzoom, 0x80, 0x80, 0x80);
}

static void ModChar_Free(Character *character)
{
	(void)character;
}

ModChar *ModChar_New(const ModChr *chr, u8 flags)
{
	//Allocate object
	ModChar *this = Mem_Alloc(sizeof(ModChar) + sizeof(Animation) * ModAnim_Max);
	if (this == NULL)
	{
		sprintf(error_msg, "[ModChar_New] Failed to allocate character");
		ErrorLock();
		return NULL;
	}
	
	//Get data
	const u8 *base = (const u8*)chr;
	this->chr = chr;
	this->frames = (const ModFrame*)(base + chr->off_frame);
	this->data = base + chr->off_data;
	this->frame = -1;
	this->right = false;
	this->hold_step = -0x8000;
	
	this->anims = (Animation*)(this + 1);
	const u8 *anim = base + chr->off_anim;
	for (u8 i = 0; i < ModAnim_Max; i++, anim += 4)
	{
		u16 script = anim[2] | (anim[3] << 8);
		this->anims[i].spd = anim[0];
		this->anims[i].script = (i < chr->anims && script != 0xFFFF) ? (base + chr->off_script + script) : NULL;
	}
	
	//Initialize character
	this->character.tick = ModChar_Tick;
	this->character.set_anim = ModChar_SetAnim;
	this->character.free = ModChar_Free;
	
	this->character.spec = (flags & MODCHAR_PLAYER) ? CHAR_SPEC_MISSANIM : 0;
	this->character.health_i = chr->icon;
	this->character.focus_x = (fixed_t)chr->focus_x << FIXED_SHIFT;
	this->character.focus_y = (fixed_t)chr->focus_y << FIXED_SHIFT;
	this->character.focus_zoom = chr->focus_zoom;
	
	Animatable_Init(&this->character.animatable, this->anims);
	Character_Init(&this->character, (fixed_t)chr->x << FIXED_SHIFT, (fixed_t)chr->y << FIXED_SHIFT);
	this->character.pad_held = 0;
	return this;
}
