/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#ifndef PSXF_GUARD_PAUSE_H
#define PSXF_GUARD_PAUSE_H

#include "psx.h"

//Pause menu
void Pause_Load(void);  //Called while a stage is loading, before its music
void Pause_Died(void);  //Counts the deaths that the menu shows
void Pause_Start(void);
boolean Pause_Active(void);
boolean Pause_Tick(void); //Returns true while the game is paused
void Pause_Leave(void); //The transition out of the stage has ended
boolean Pause_Practice(void); //Practice mode, the player can't die

#endif
