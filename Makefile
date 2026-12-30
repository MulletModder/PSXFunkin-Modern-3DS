TARGET = funkin
TYPE = ps-exe

SRCS = src/boot/main.c \
       src/boot/mutil.c \
       src/boot/random.c \
       src/boot/archive.c \
       src/boot/lz4.c \
       src/boot/font.c \
       src/boot/trans.c \
       src/boot/loadscr.c \
       src/boot/menu.c \
       src/boot/stage.c \
       src/boot/death.c \
       src/boot/pause.c \
       src/boot/result.c \
       src/boot/cutscene.c \
       src/boot/psx/psx.c \
       src/boot/psx/io.c \
       src/boot/psx/gfx.c \
       src/boot/psx/audio.c \
       src/boot/psx/pad.c \
       src/boot/psx/timer.c \
       src/boot/animation.c \
       src/boot/character.c \
       src/boot/modchar.c \
       src/boot/object.c \
       src/boot/object/combo.c \
       src/boot/object/splash.c \
       src/menu/menu.c \
       src/boot/freeplay.c \
       src/freeplay/freeplay.c \
       src/modern/modern.c \
       src/movie/movie.c \
       src/movie/mdec.c \
       src/movie/vlc.c \
       src/movie/vlcdec.s \
       src/talk/talk.c \
       src/results/results.c \
       src/week1/week1.c \
       src/week2/week2.c \
       src/week3/week3.c \
       src/week4/week4.c \
       src/week6/week6.c \
       mips/common/crt0/crt0.s

OVERLAYSCRIPT  ?= overlay.ld
OVERLAYSECTION ?= .menu .freeplay .week1 .week2 .week3 .week4 .week6 .modern .movie .talk .results

CPPFLAGS += -Wall -Wextra -pedantic -Isrc/ -mno-check-zero-division
#Open-source PSn00bSDK libraries (build them with mips/psn00b/build_libs.sh)
LDFLAGS += -Wl,--start-group -lpsxgpu -lpsxcd -lpsxspu -lpsxetc -lpsxapi -lc -Wl,--end-group

include mips/common.mk

include iso/modern/modern.mk

all: \
	iso/pause/font.bin \
	iso/menu/menu.exe \
	iso/freeplay/freeplay.exe \
	iso/movie/movie.exe \
	iso/talk/talk.exe \
	iso/results/results.exe \
	iso/week1/week1.exe \
	iso/week2/week2.exe \
	iso/week3/week3.exe \
	iso/week4/week4.exe \
	iso/week6/week6.exe \
	$(MODERN_EXE)

iso/%.exe:
	tools/funkinexepak/funkinexepak $@ $^

#Both fonts, the second one starts at sector 8
iso/pause/font.bin: iso/font/bold.tim iso/font/arial.tim
	mkdir -p iso/pause
	cp iso/font/bold.tim $@
	dd if=iso/font/arial.tim of=$@ bs=2048 seek=8 conv=notrunc status=none

iso/menu/menu.exe: Overlay.menu iso/menu/back.tim iso/menu/ng.tim iso/menu/story.tim iso/menu/title.tim iso/font/bold.tim iso/font/arial.tim
iso/movie/movie.exe: Overlay.movie
iso/talk/talk.exe: Overlay.talk
iso/results/results.exe: Overlay.results
iso/week1/week1.exe: Overlay.week1 iso/stage/hud0.tim iso/week1/hud1.tim iso/week1/back0.tim iso/week1/back1.tim
iso/week2/week2.exe: Overlay.week2 iso/stage/hud0.tim iso/week1/hud1.tim iso/week2/back0.tim iso/week2/back1.tim iso/week2/back2.tim
iso/week3/week3.exe: Overlay.week3 iso/stage/hud0.tim iso/week1/hud1.tim iso/week3/back0.tim iso/week3/back1.tim iso/week3/back2.tim iso/week3/back3.tim iso/week3/back4.tim iso/week3/back5.tim
iso/week4/week4.exe: Overlay.week4 iso/stage/hud0.tim iso/week1/hud1.tim iso/week4/back0.tim iso/week4/back1.tim iso/week4/back2.tim iso/week4/back3.tim iso/week4/back4.tim
iso/week6/week6.exe: Overlay.week6 iso/week6/hud0.tim iso/week6/hud1.tim iso/week6/back0.tim iso/week6/back1.tim iso/week6/back2.tim iso/week6/back3.tim
iso/freeplay/freeplay.exe: Overlay.freeplay iso/freeplay/sback0.tim iso/freeplay/sback1.tim iso/freeplay/sui.tim iso/freeplay/backbf0.tim iso/freeplay/backbf1.tim iso/freeplay/backpico0.tim iso/freeplay/backpico1.tim iso/freeplay/ui.tim iso/font/bold.tim iso/font/arial.tim iso/freeplay/bf.chr iso/freeplay/pico.chr iso/freeplay/locked.chr iso/freeplay/gf.chr iso/freeplay/nene.chr iso/freeplay/djbf.chr iso/freeplay/djpico.chr
