# VGM web player - builds the music library and every visualizer.
# EA#5 program files land in dist/ (TIFILES format, e.g. dist/PIANO1).

PLAYERS = balls piano chuck blinken fft f18aballs tracker

.PHONY: all lib clean test launcher cart $(PLAYERS)

all: $(PLAYERS) launcher cart

lib:
	$(MAKE) -C lib/libtivgm2

$(PLAYERS): lib
	$(MAKE) -C players/$@

# MUSICBOX1 starts the chain - built to dist/launcher/
launcher: lib
	$(MAKE) -C launcher

# the launcher as an 8K cartridge, menu title JUKEBOX - dist/launcher/JUKEBOX8.bin
# (after launcher, because they share object files)
cart: launcher
	$(MAKE) -C launcher cart

test: all
	test/runsim.sh

clean:
	rm -rf build dist
