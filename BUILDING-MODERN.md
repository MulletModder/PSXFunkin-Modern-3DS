# Modern songs, characters and Freeplay for PSXFunkin

Builds with the open-source PSn00bSDK libraries (in `mips/psn00b`), so Sony's SDK isn't needed.
On Debian or Ubuntu: `gcc-mipsel-linux-gnu g++ make ffmpeg python3-pil python3-numpy libav*-dev libtinyxml2-dev`,
and [mkpsxiso](https://github.com/Lameguy64/mkpsxiso).

## Assets from your copy of the game (0.8)

Put them in one folder, ASSETS, holding `data` (with the songs' .ogg files in `data/songs`), `shared`, `week1` to `week7`, `weekend1`
and `images` (with `images/icons`). LOOSE is a folder with the pictures and atlases of the menus, Freeplay and character select.
PREVIEW is any folder for pictures to check the result with.

    make -f Makefile.tools
    python3 tools/fnfimport/abot.py       ASSETS iso PREVIEW/abot.png
    python3 tools/fnfimport/uiart.py      ASSETS LOOSE iso PREVIEW/ui.png
    python3 tools/fnfimport/freeplayui.py ASSETS LOOSE iso PREVIEW
    python3 tools/fnfimport/deaths.py     ASSETS iso PREVIEW
    python3 tools/fnfimport/weeks.py      ASSETS LOOSE iso src --preview PREVIEW

The pictures, characters and charts are already here. Only the music has to be made again (weeks.py), because it's too large.
`weeks.py ... W1P` makes one week, `--no-audio` leaves the music alone. The table at the top of weeks.py lists every week,
with its stage, characters and songs. The song list in Freeplay comes from there too.

## Building

    make -f Makefile.tim
    make -f Makefile.cht
    make -f Makefile.toh
    make -f Makefile.mus
    make
    mkpsxiso -y funkin.xml

## How it fits together

- `src/modern/modern.c`: plays every modern week. Everything it needs is in the week's own file, in the order that weeks.py writes.
- `src/boot/modchar.c`: characters with one packed texture per frame (`.chr`, made by chr.py).
- `src/freeplay/freeplay.c`: Freeplay and character select.
- `src/boot/death.c`: game over.
