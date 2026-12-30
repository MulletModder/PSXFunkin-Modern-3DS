/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#ifndef PSXF_GUARD_RESULTS_H
#define PSXF_GUARD_RESULTS_H

#include "psx.h"
#include "boot/result.h"

//Only while the results overlay is loaded, see boot/result.c
void Results_Run(const ResultTally *tally, u8 stage, u8 diff, boolean story);

#endif
