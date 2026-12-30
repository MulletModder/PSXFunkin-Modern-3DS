/*
 * funkinlzpak
 * Packs a file as a little-endian u32 raw size followed by an LZ4 block
 * (standard LZ4 block format, unpacked on the console by src/boot/lz4.c)
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

static uint8_t *op;

static void PutLen(size_t n)
{
	for (; n >= 255; n -= 255)
		*op++ = 255;
	*op++ = n;
}

static void PutSeq(const uint8_t *lit, size_t lits, size_t off, size_t len)
{
	uint8_t *tok = op++;
	*tok = (lits < 15 ? lits : 15) << 4;
	if (lits >= 15)
		PutLen(lits - 15);
	memcpy(op, lit, lits);
	op += lits;
	if (len == 0)
		return;
	*op++ = off;
	*op++ = off >> 8;
	len -= 4;
	*tok |= len < 15 ? len : 15;
	if (len >= 15)
		PutLen(len - 15);
}

static size_t Match(const uint8_t *src, size_t size, size_t i, size_t *off)
{
	//Inputs are tiny, so just try every offset
	size_t best = 3, max = (size > i + 5) ? size - 5 - i : 0;
	if (i + 12 > size)
		return 0;
	for (size_t o = 1; o <= i && o < 65536; o++)
	{
		const uint8_t *a = src + i, *b = a - o;
		if (best >= max || a[best] != b[best] || a[0] != b[0])
			continue;
		size_t l = 0;
		while (l < max && a[l] == b[l])
			l++;
		if (l > best)
		{
			best = l;
			*off = o;
		}
	}
	return best >= 4 ? best : 0;
}

int main(int argc, char *argv[])
{
	if (argc < 3)
	{
		printf("usage: funkinlzpak out.lz in\n");
		return 0;
	}
	FILE *fp = fopen(argv[2], "rb");
	if (fp == NULL)
	{
		printf("Failed to open %s\n", argv[2]);
		return 1;
	}
	fseek(fp, 0, SEEK_END);
	size_t size = ftell(fp);
	rewind(fp);
	uint8_t *src = malloc(size), *dst = malloc(size + size / 128 + 64);
	if (fread(src, 1, size, fp) != size)
		return 1;
	fclose(fp);
	
	op = dst;
	*op++ = size; *op++ = size >> 8; *op++ = size >> 16; *op++ = size >> 24;
	size_t anchor = 0, i = 0;
	while (i < size)
	{
		size_t off = 0, len = Match(src, size, i, &off);
		if (len == 0)
		{
			i++;
			continue;
		}
		//Take a literal if the next position matches better
		size_t off2 = 0;
		if (Match(src, size, i + 1, &off2) > len + 1)
		{
			i++;
			continue;
		}
		PutSeq(src + anchor, i - anchor, off, len);
		anchor = i += len;
	}
	PutSeq(src + anchor, size - anchor, 0, 0);
	
	fp = fopen(argv[1], "wb");
	if (fp == NULL || fwrite(dst, 1, op - dst, fp) != (size_t)(op - dst))
	{
		printf("Failed to write %s\n", argv[1]);
		return 1;
	}
	fclose(fp);
	return 0;
}
