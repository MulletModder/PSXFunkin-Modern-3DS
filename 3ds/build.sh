#!/bin/bash
# run inside devkitpro/devkitarm, with this folder's parent mounted at /w
set -e; cd /w/sapp; mkdir -p build
export PATH=$PATH:/opt/devkitpro/devkitARM/bin
A="-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft"
F="$A -O2 -Wall -mword-relocations -D__3DS__ -D_3DS -DARM11 -DUSE_CTRULIB_2 -I/opt/devkitpro/libctru/include"
for f in main svc; do arm-none-eabi-gcc $F -c src/$f.c -o build/$f.o; done
arm-none-eabi-gcc -specs=3dsx.specs $A build/main.o build/svc.o ../core/pcsx_rearmed_libretro_ctr.a -L/opt/devkitpro/libctru/lib -L/opt/devkitpro/portlibs/3ds/lib -lz -lctru -lm -Wl,--defsym,__heap_size=__ctru_heap_size -Wl,--defsym,__linear_heap_size=__ctru_linear_heap_size -Wl,-Map,build/app.map -o build/app_sym.elf
arm-none-eabi-strip -o build/app.elf build/app_sym.elf
