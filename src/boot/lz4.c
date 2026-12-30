/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#include "lz4.h"

__attribute__((optimize("O2")))
u32 Lz4_Unpack(const u8 *src, u8 *dst, u32 max)
{
	u32 size = src[0] | (src[1] << 8) | (src[2] << 16) | (src[3] << 24);
	if (size > max)
		return 0;
	src += 4;
	
	u8 *end = dst + size;
	while (1)
	{
		//Copy literals
		u32 token = *src++;
		u32 len = token >> 4;
		if (len == 15)
		{
			u32 c;
			do { c = *src++; len += c; } while (c == 255);
		}
		for (; len != 0; len--)
			*dst++ = *src++;
		if (dst >= end)
			break;
		
		//Copy match
		u32 off = src[0] | (src[1] << 8);
		src += 2;
		len = token & 15;
		if (len == 15)
		{
			u32 c;
			do { c = *src++; len += c; } while (c == 255);
		}
		len += 4;
		
		const u8 *from = dst - off;
		if (off >= 4 && ((off | (u32)dst) & 3) == 0)
		{
			//Word aligned copy
			for (; len >= 4; len -= 4, dst += 4, from += 4)
				*(u32*)dst = *(const u32*)from;
		}
		for (; len != 0; len--)
			*dst++ = *from++;
	}
	return size;
}
