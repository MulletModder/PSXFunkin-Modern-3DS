/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#ifndef PSXF_GUARD_LZ4_H
#define PSXF_GUARD_LZ4_H

#include "psx.h"

//Unpacks data made by tools/funkinlzpak, returns the unpacked size (0 if it doesn't fit)
u32 Lz4_Unpack(const u8 *src, u8 *dst, u32 max);

#endif
