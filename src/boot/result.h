/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#ifndef PSXF_GUARD_RESULT_H
#define PSXF_GUARD_RESULT_H

#include "psx.h"

//What the results screen shows
typedef struct
{
	u32 score;
	u16 hits[4]; //Sick, good, bad, shit
	u16 missed, max_combo, total;
} ResultTally;

void Result_Clear(void); //A new week or song from the menu
void Result_Start(void); //A song starts
void Result_Song(void);  //The song has ended (more calls do nothing)
void Result_Show(void);  //Shows the screen, if a song has ended

#endif
