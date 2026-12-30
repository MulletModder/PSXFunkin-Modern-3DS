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
       src/boot/psx/psx.c \
       src/boot/psx/io.c \
       src/boot/psx/gfx.c \
       src/boot/psx/audio.c \
       src/boot/psx/pad.c \
       src/boot/psx/timer.c \
       src/boot/psx/movie.c \
       src/boot/animation.c \
       src/boot/character.c \
       src/boot/object.c \
       src/boot/object/combo.c \
       src/boot/object/splash.c \
       src/menu/menu.c \
       src/weekend1/weekend1.c \
       src/weekend1b/weekend1b.c \
       src/week1/week1.c \
       src/week2/week2.c \
       src/week3/week3.c \
       src/week4/week4.c \
       src/week6/week6.c \
       mips/common/crt0/crt0.s

OVERLAYSCRIPT  ?= overlay.ld
OVERLAYSECTION ?= .menu .week1 .week2 .week3 .week4 .week6 .weekend1 .weekend1b

CPPFLAGS += -Wall -Wextra -pedantic -Isrc/ -mno-check-zero-division
#Open-source PSn00bSDK libraries (build them with mips/psn00b/build_libs.sh)
LDFLAGS += -Wl,--start-group -lpsxgpu -lpsxcd -lpsxspu -lpsxetc -lpsxapi -lc -Wl,--end-group

include mips/common.mk

all: \
	iso/menu/menu.exe \
	iso/week1/week1.exe \
	iso/week2/week2.exe \
	iso/week3/week3.exe \
	iso/week4/week4.exe \
	iso/week6/week6.exe \
	iso/weekend1/weekend1.exe \
	iso/weekend1/weekend1e.exe \
	iso/weekend1/weekend1b.exe

iso/%.exe:
	tools/funkinexepak/funkinexepak $@ $^

iso/menu/menu.exe: Overlay.menu iso/menu/back.tim iso/menu/ng.tim iso/menu/story.tim iso/menu/title.tim iso/font/bold.tim iso/font/arial.tim
iso/week1/week1.exe: Overlay.week1 iso/stage/hud0.tim iso/week1/hud1.tim iso/week1/back0.tim iso/week1/back1.tim
iso/week2/week2.exe: Overlay.week2 iso/stage/hud0.tim iso/week1/hud1.tim iso/week2/back0.tim iso/week2/back1.tim iso/week2/back2.tim
iso/week3/week3.exe: Overlay.week3 iso/stage/hud0.tim iso/week1/hud1.tim iso/week3/back0.tim iso/week3/back1.tim iso/week3/back2.tim iso/week3/back3.tim iso/week3/back4.tim iso/week3/back5.tim
iso/week4/week4.exe: Overlay.week4 iso/stage/hud0.tim iso/week1/hud1.tim iso/week4/back0.tim iso/week4/back1.tim iso/week4/back2.tim iso/week4/back3.tim iso/week4/back4.tim
iso/week6/week6.exe: Overlay.week6 iso/week6/hud0.tim iso/week6/hud1.tim iso/week6/back0.tim iso/week6/back1.tim iso/week6/back2.tim iso/week6/back3.tim
iso/weekend1/weekend1.exe: Overlay.weekend1 iso/stage/hud0.tim iso/weekend1/hud1.tim iso/weekend1/sky0.tim iso/weekend1/road0.tim iso/weekend1/road1.tim iso/weekend1/fg0.tim iso/weekend1/fg1.tim
iso/weekend1/weekend1e.exe: Overlay.weekend1 iso/stage/hud0.tim iso/weekend1/hud1.tim iso/weekend1/skye0.tim iso/weekend1/roade0.tim iso/weekend1/roade1.tim iso/weekend1/fge0.tim iso/weekend1/fge1.tim
iso/weekend1/weekend1b.exe: Overlay.weekend1b iso/stage/hud0.tim iso/weekend1/hud1.tim iso/weekend1/skye0.tim iso/weekend1/roade0.tim iso/weekend1/roade1.tim iso/weekend1/fge0.tim iso/weekend1/fge1.tim
