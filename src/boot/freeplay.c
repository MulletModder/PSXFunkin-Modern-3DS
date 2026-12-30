/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#include "freeplay/freeplay.h"

#include "main.h"

FreeplayState freeplay_state = {0, 1, StageDiff_Normal};

void Freeplay_Load(void)
{
	//Load overlay then call load function
	Overlay_Load("\\MENU\\FREEPLAY.EXE;1");
	Freeplay_Load2();
	gameloop = GameLoop_Freeplay;
}
