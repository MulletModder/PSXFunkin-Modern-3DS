/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

/*
  Game over.
  A week can say how its player loses with stageoverlay_death. Everything in
  StageDeath is optional: without an animation the player freezes in place on
  a black screen, and without a hook the week gets Boyfriend's animation if
  the player is stage.player.
*/

#ifndef PSXF_GUARD_DEATH_H
#define PSXF_GUARD_DEATH_H

#include "psx.h"

typedef struct
{
	const char *arc; //Animation made by tools/singstar/death.py
	const char *mus; //Music while waiting
	const char *sfx; //Sounds made by tools/funkinsfxpak: 0 is the retry sound, then the losing sounds
	u8 sound;        //Which losing sound to play
} StageDeath;

//Set by a week's SetPtr, called when the stage loads (for the sounds) and when the player loses
typedef const StageDeath *(*StageOverlay_Death)(void);
extern StageOverlay_Death stageoverlay_death;

void Death_Load(void);  //Call once the stage's characters are loaded
void Death_Start(void); //The player has lost
void Death_Tick(void);
void Death_Free(void);

#endif
