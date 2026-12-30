#!/bin/sh
# packs FunkinPSX.cia (romfs holds the disc and the three screens from art.py)
set -e; cd "$(dirname "$0")"; B=build/bannertool; M=build/makerom
$B makebanner -ci cia/banner.cgfx -a cia/banner.wav -o build/banner.bnr >/dev/null
$B makesmdh -s "Funkin PSX" -l "Friday Night Funkin' PSX, modern weeks" -p "PSXFunkin on PCSX ReARMed" -i cia/icon48.png -o build/icon.icn >/dev/null
$M -f cia -target t -exefslogo -rsf cia/app.rsf -elf build/app.elf -icon build/icon.icn -banner build/banner.bnr -ver 64 -o FunkinPSX.cia
