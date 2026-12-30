/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#include "psx.h"

#include <stdlib.h>

//Arguments
int my_argc;
char **my_argv;

//PSX functions
void PSX_Init(void)
{
	//The SDK's CD filesystem and debug font need a small malloc heap of their own
	//(the game's own heap lives after the overlays and is reset with them)
	static u8 sdk_heap[0x4000] __attribute__((aligned(16)));
	InitHeap(sdk_heap, sizeof(sdk_heap));
	
	//Install the interrupt handlers before anything uses them
	ResetGraph(0);
}

void PSX_Quit(void)
{
	
}

boolean PSX_Running(void)
{
	return true;
}
