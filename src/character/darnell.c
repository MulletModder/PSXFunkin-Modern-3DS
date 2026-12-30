/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

//Darnell (Weekend 1)

#include "sheetchar.h"
#include "iso/darnell/frames.h"

static const u8 char_darnell_arc[] __attribute__((aligned(4))) = {
	#include "iso/darnell/main.arc.h"
};

static const CharFrame char_darnell_frame[] = {
	DARNELL_FRAMES
};

static const Animation char_darnell_anim[CharAnim_Max] = {
	SHEET_SHARED(Darnell_i0),
};

static void Char_Darnell_Tick(Character *character)
{
	SheetChar *this = (SheetChar*)character;
	
	//Perform idle dance
	Character_PerformIdle(character);
	
	//Animate and draw
	Animatable_Animate(&character->animatable, (void*)this, SheetChar_SetFrame);
	Character_Draw(character, &this->tex, &char_darnell_frame[this->frame]);
}

static Character *Char_Darnell_New(fixed_t x, fixed_t y)
{
	SheetChar *this = SheetChar_New(x, y, char_darnell_arc, char_darnell_frame, char_darnell_anim);
	this->character.tick = Char_Darnell_Tick;
	
	this->character.health_i = 2;
	this->character.focus_x = FIXED_DEC(120,1);
	this->character.focus_y = FIXED_DEC(-84,1);
	this->character.focus_zoom = FIXED_DEC(77,100);
	return (Character*)this;
}
