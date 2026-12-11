# VGM web player - builds the music library and every visualizer.
# EA#5 program files land in dist/ (TIFILES format, e.g. dist/PIANO1).

PLAYERS = balls piano chuck blinken fft f18aballs

.PHONY: all lib clean test launcher $(PLAYERS)

all: $(PLAYERS) launcher

lib:
	$(MAKE) -C lib/libtivgm2

$(PLAYERS): lib
	$(MAKE) -C players/$@

# MUSICBOX1 starts the chain - built to dist/launcher/
launcher: lib
	$(MAKE) -C launcher

test: all
	test/runsim.sh

clean:
	rm -rf build dist
