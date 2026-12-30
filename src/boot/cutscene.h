/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#ifndef PSXF_GUARD_CUTSCENE_H
#define PSXF_GUARD_CUTSCENE_H

#include "psx.h"

//Cutscenes before and after songs. Playing one replaces the loaded overlay and
//everything in the heap.
boolean Cutscene_Has(u8 stage, boolean end, boolean story);
void Cutscene_Play(u8 stage, boolean end, boolean story);

#endif
