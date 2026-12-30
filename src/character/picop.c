/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

//Pico, playable (Weekend 1 and Pico mixes)

#include "sheetchar.h"
#include "iso/picop/frames.h"

static const u8 char_picop_arc[] __attribute__((aligned(4))) = {
	#include "iso/picop/main.arc.h"
};

static const CharFrame char_picop_frame[] = {
	PICOP_FRAMES
};

static const Animation char_picop_anim[PlayerAnim_Max] = {
	SHEET_SHARED(Picop_i0),
	SHEET_MISS(Picop_ml0), //PlayerAnim_LeftMiss
	SHEET_MISS(Picop_md0), //PlayerAnim_DownMiss
	SHEET_MISS(Picop_mu0), //PlayerAnim_UpMiss
	SHEET_MISS(Picop_mr0), //PlayerAnim_RightMiss
	SHEET_NONE, //PlayerAnim_Peace
	SHEET_NONE, //PlayerAnim_Sweat
};

static void Char_PicoP_Tick(Character *character)
{
	SheetChar *this = (SheetChar*)character;
	
	//Return to idle once done singing
	if ((character->pad_held & (INPUT_LEFT | INPUT_DOWN | INPUT_UP | INPUT_RIGHT)) == 0)
		Character_CheckEndSing(character);
	
	//Perform idle dance
	u8 anim = character->animatable.anim;
	if ((stage.flag & STAGE_FLAG_JUST_STEP) && Animatable_Ended(&character->animatable) &&
	    !SheetChar_IsSing(anim) && !(anim >= PlayerAnim_LeftMiss && anim <= PlayerAnim_RightMiss) &&
	    (stage.song_step & 0x7) == 0)
		character->set_anim(character, CharAnim_Idle);
	
	//Animate and draw
	Animatable_Animate(&character->animatable, (void*)this, SheetChar_SetFrame);
	Character_Draw(character, &this->tex, &char_picop_frame[this->frame]);
}

static Character *Char_PicoP_New(fixed_t x, fixed_t y)
{
	SheetChar *this = SheetChar_New(x, y, char_picop_arc, char_picop_frame, char_picop_anim);
	this->character.tick = Char_PicoP_Tick;
	
	this->character.spec = CHAR_SPEC_MISSANIM;
	this->character.health_i = 3;
	this->character.focus_x = FIXED_DEC(-92,1);
	this->character.focus_y = FIXED_DEC(-76,1);
	this->character.focus_zoom = FIXED_DEC(77,100);
	return (Character*)this;
}
