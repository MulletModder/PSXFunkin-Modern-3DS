/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#ifndef PSXF_GUARD_FREEPLAY_FREEPLAY_H
#define PSXF_GUARD_FREEPLAY_FREEPLAY_H

#include "boot/stage.h"

//Things to remember while a song is played
typedef struct
{
	u8 player; //0 Boyfriend, 1 Pico
	u8 song, diff;
} FreeplayState;

extern FreeplayState freeplay_state;

//Freeplay functions
void Freeplay_Load(void);
void Freeplay_Load2(void);
void Freeplay_Tick(void);

#endif
