#!/bin/bash
# Builds the open-source PSn00bSDK libraries this port links against (no Sony PsyQ SDK needed).
# usage: mips/psn00b/build_libs.sh /path/to/PSn00bSDK/libpsn00b
set -e
SRC=$1; OUT=$(cd "$(dirname "$0")" && pwd)/lib; TMP=$(mktemp -d)
P=mipsel-linux-gnu; F="-march=r3000 -mtune=r3000 -mabi=32 -EL -msoft-float -mfp32 -G0 -fno-pic -mno-abicalls -mno-gpopt -mno-shared -ffreestanding -fno-builtin -nostdlib -fdata-sections -ffunction-sections -fsigned-char -fno-strict-overflow -fno-stack-protector -mno-llsc -O2 -DNDEBUG=1 -DPSN00BSDK=1 -I$SRC/include"
for l in libc psxapi psxcd psxetc psxgpu psxspu; do
  n=${l#lib}; mkdir -p $TMP/$l; objs=()
  for f in $(find $SRC/$l -name '*.c' -o -name '*.s'); do
    case $f in */start.c|*/_start.s|*/dl.c|*/_dl_*) continue;; esac
    o=$TMP/$l/$(basename $f).o
    (cd $(dirname $f) && $P-gcc $F -DSDK_LIBRARY_NAME="\"$l\"" -Wa,-I$SRC/include -c $f -o $o)
    objs+=($o)
  done
  if [ $l = psxgpu ]; then
    printf '.section .data\n.global _gpu_debug_font\n.global _gpu_debug_font_size\n.balign 4\n_gpu_debug_font: .incbin "%s"\n.balign 4\n_gpu_debug_font_size: .word 0\n' $SRC/psxgpu/dbugfont.tim > $TMP/font.s
    $P-gcc $F -c $TMP/font.s -o $TMP/$l/font_bin.o; objs+=($TMP/$l/font_bin.o)
  fi
  rm -f $OUT/lib$n.a; $P-ar rcs $OUT/lib$n.a "${objs[@]}"
done
rm -r $TMP; ls -la $OUT
