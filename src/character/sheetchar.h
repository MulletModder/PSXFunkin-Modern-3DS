/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

/*
  Characters with one packed texture per frame.
  Every frame is its own LZ4 packed TIM, unpacked right before it's shown, so
  a character can have a lot of frames without filling up memory.
*/

#ifndef PSXF_GUARD_SHEETCHAR
#define PSXF_GUARD_SHEETCHAR

#include "boot/character.h"
#include "boot/mem.h"
#include "boot/stage.h"
#include "boot/main.h"
#include "boot/lz4.h"

typedef struct
{
	//Character base structure
	Character character;
	
	//Render data and state
	const u8 *arc;
	const CharFrame *frames;
	
	Gfx_Tex tex;
	u8 frame;
	
	//Event state
	s16 hold_step;  //Don't return to idle before this step
	boolean locked; //Ignore notes while holding
} SheetChar;

static u32 sheetchar_buf[0x2800 / 4];

static void SheetChar_SetFrame(void *user, u8 frame)
{
	SheetChar *this = (SheetChar*)user;
	if (frame == this->frame)
		return;
	this->frame = frame;
	
	//Archive entries are 16 bytes, with the file position in the last 4
	const u8 *data = this->arc + ((const u32*)this->arc)[(this->frames[frame].tex << 2) + 3];
	if (Lz4_Unpack(data, (u8*)sheetchar_buf, sizeof(sheetchar_buf)) == 0)
	{
		sprintf(error_msg, "[SheetChar_SetFrame] Frame %d is too large", frame);
		ErrorLock();
	}
	Gfx_LoadTex(&this->tex, (IO_Data)sheetchar_buf, 0);
}

static boolean SheetChar_Holding(SheetChar *this)
{
	if (stage.song_step < this->hold_step)
		return true;
	this->locked = false;
	return false;
}

__attribute__((unused)) static void SheetChar_Hold(SheetChar *this, u8 anim, s16 until, boolean lock)
{
	//Play an event animation until the given step
	this->locked = false;
	Animatable_SetAnim(&this->character.animatable, anim);
	this->hold_step = until;
	this->locked = lock;
}

static boolean SheetChar_IsSing(u8 anim)
{
	return anim >= CharAnim_Left && anim <= CharAnim_RightAlt;
}

static void SheetChar_SetAnim(Character *character, u8 anim)
{
	SheetChar *this = (SheetChar*)character;
	if (this->locked && SheetChar_Holding(this))
		return;
	
	this->hold_step = -0x8000;
	Animatable_SetAnim(&character->animatable, anim);
	Character_CheckStartSing(character);
}

static void SheetChar_Free(Character *character)
{
	(void)character;
}

static SheetChar *SheetChar_New(fixed_t x, fixed_t y, const u8 *arc, const CharFrame *frames, const Animation *anims)
{
	//Allocate object
	SheetChar *this = Mem_Alloc(sizeof(SheetChar));
	if (this == NULL)
	{
		sprintf(error_msg, "[SheetChar_New] Failed to allocate character");
		ErrorLock();
		return NULL;
	}
	
	//Initialize character
	this->arc = arc;
	this->frames = frames;
	this->hold_step = -0x8000;
	this->locked = false;
	this->frame = 0xFF;
	
	this->character.set_anim = SheetChar_SetAnim;
	this->character.free = SheetChar_Free;
	
	this->character.spec = 0;
	Animatable_Init(&this->character.animatable, anims);
	Character_Init(&this->character, x, y);
	return this;
}

//Common animation scripts, b is the first frame
#define SHEET_IDLE(b) {2, (const u8[]){(b), (b)+1, (b)+2, (b)+3, (b)+4, (b)+5, (b)+6, ASCR_BACK, 1}}
#define SHEET_SING(b) {2, (const u8[]){(b), (b)+1, (b)+2, ASCR_BACK, 1}}
#define SHEET_MISS(b) {2, (const u8[]){(b), (b), (b)+1, ASCR_BACK, 1}}
#define SHEET_NONE    {0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}}
//idle 7 frames, then left, down, up, right with 3 each
#define SHEET_SHARED(b) \
	SHEET_IDLE(b), \
	SHEET_SING((b) +  7), SHEET_SING((b) +  7), \
	SHEET_SING((b) + 10), SHEET_SING((b) + 10), \
	SHEET_SING((b) + 13), SHEET_SING((b) + 13), \
	SHEET_SING((b) + 16), SHEET_SING((b) + 16)

#endif
