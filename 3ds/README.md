# The 3DS app

A small front end around the PCSX ReARMed emulator that starts the disc.

- `src/`: the front end (GPLv3; `svc.c` comes from RetroArch)
- `art.py`: makes the banner, icon and bottom screens
- `cia.sh`: packs `FunkinPSX.cia`
- `pc/`: the kit that shows the QR code. `FunkinPSX.cia` goes next to "Show QR code.bat"

## Build

Make a folder W. Put this folder in it as `sapp`, and [PCSX ReARMed](https://github.com/libretro/pcsx_rearmed) at commit `e18c574`, with its submodules, as `core`.

    docker run --rm -v W:/w -w /w/core devkitpro/devkitarm bash -c 'export CTRULIB=$DEVKITPRO/libctru; make -f Makefile.libretro platform=ctr -j4'
    docker run --rm -v W:/w devkitpro/devkitarm bash /w/sapp/build.sh

Then put the disc's `PSXFunkin.bin` in `romfs` as `FunkinPSX.bin`, and [makerom](https://github.com/3DSGuy/Project_CTR) and [bannertool](https://github.com/carstene1ns/3ds-bannertool) in `build`, and run:

    sh cia.sh

Raise the number after `-ver` in `cia.sh` for an update.
