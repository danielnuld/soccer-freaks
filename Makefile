# Soccer Freaks. FREAK is a checkout of Freak Engine; its docs say how to install the tools.
#   make        out/soccerfreaks.elf
#   make iso    out/Soccer Freaks.iso
#   make check  the tests, on the PC
FREAK      ?= ../freak-engine
GAME       := soccerfreaks
SOURCES    := $(wildcard src/*.c src/*/*.c)
GAME_FLAGS := -Isrc
ASSETS     := $(wildcard assets/*.bin src/*.h src/*/*.h)

all: out/$(GAME).elf

include $(FREAK)/game.mk

$(FREAK)/out/libfreak.a:
	$(MAKE) -C $(FREAK)

iso: out/$(GAME).elf
	$(FREAK)/tools/make_iso.sh $< "out/Soccer Freaks.iso" SCFK_000.01 SOCCERFREAKS

check:
	tools/check.sh

clean:
	rm -rf out

.PHONY: all iso check clean
