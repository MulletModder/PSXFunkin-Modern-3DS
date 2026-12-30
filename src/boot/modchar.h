/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

/*
  Characters made by tools/fnfimport/chr.py. One .chr file holds everything
  about a character: animations, and a small packed texture for every frame,
  which is unpacked right before it's shown.
*/

#ifndef PSXF_GUARD_MODCHAR_H
#define PSXF_GUARD_MODCHAR_H

#include "character.h"
#include "stage.h"
#include "modanim.h"

#define MODCHAR_DANCER (1 << 0) //Dances left and right instead of having an idle animation
#define MODCHAR_PLAYER (1 << 1) //Is played with the pad

typedef struct
{
	u16 w, h;   //Texture size
	s16 x, y;   //Position from the character's feet, 1/4 pixels
	u16 dw, dh; //Size on screen, 1/4 pixels
	u32 data;
} ModFrame;

typedef struct
{
	char magic[4];
	u16 frames, anims;
	s16 focus_x, focus_y;
	u16 focus_zoom;
	u8 icon, flags;
	u32 raw; //Largest unpacked texture
	u32 off_frame, off_anim, off_script, off_data;
	s16 x, y; //Where the character stands
} ModChr;

typedef struct
{
	//Character base structure
	Character character;
	
	//Data and state
	const ModChr *chr;
	const ModFrame *frames;
	const u8 *data;
	Gfx_Tex tex;
	s16 frame;
	boolean right; //Danced right last
	s16 hold_step; //Don't dance before this step
	Animation *anims; //Allocated together with the character
} ModChar;

void ModChar_SetBuffer(void *buffer, u32 size); //Shared by all characters, has to fit the largest texture
ModChar *ModChar_New(const ModChr *chr, u8 flags);
boolean ModChar_Has(ModChar *this, u8 anim);
void ModChar_Hold(ModChar *this, u8 anim, s16 steps); //Play a special animation
void ModChar_Animate(ModChar *this);
void ModChar_Draw(ModChar *this, fixed_t x, fixed_t y, fixed_t zoom, u8 r, u8 g, u8 b);

#endif
