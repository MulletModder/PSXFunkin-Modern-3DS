# Weekend 1, Erect and mixes for PSXFunkin

Builds with the open-source PSn00bSDK libraries (in `mips/psn00b`), so Sony's SDK isn't needed.
On Debian or Ubuntu: `gcc-mipsel-linux-gnu g++ make ffmpeg python3-pil python3-numpy libav*-dev libtinyxml2-dev`,
and [mkpsxiso](https://github.com/Lameguy64/mkpsxiso).

## Assets from your copy of the game (0.8)

Put them in one folder, ASSETS, holding `data` (with the songs' .ogg files in `data/songs`), `shared`, `weekend1` and `images`
(with `images/icons`). LOOSE is a folder with `diff_erect.png`, `diff_nightmare.png` and the story menu's `weekend1.png`.

    python3 tools/fnfimport/sprites.py ASSETS iso preview
    python3 tools/fnfimport/abot.py    ASSETS iso preview.png
    python3 tools/fnfimport/streets.py ASSETS iso preview.png
    python3 tools/fnfimport/streets.py ASSETS iso preview.png erect
    python3 tools/fnfimport/uiart.py   ASSETS LOOSE iso preview.png
    python3 tools/fnfimport/song.py    ASSETS iso darnell darnell:erect darnell:bf
    python3 tools/fnfimport/viz.py iso/music/darnell/Inst.wav 155 iso/chart/darnell.viz
    python3 tools/fnfimport/viz.py iso/music/darnell-erect/Inst.wav 155 iso/chart/darnell-erect.viz

The pictures and charts are already in this zip. Only the music step (song.py) has to be run, because the wav files are large.

## Building

    make -f Makefile.tools
    make -f Makefile.tim
    make -f Makefile.cht
    make -f Makefile.toh
    make -f Makefile.mus
    make
    mkpsxiso -y funkin.xml
