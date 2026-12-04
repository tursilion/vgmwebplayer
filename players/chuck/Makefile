# Chuck Rock visualizer (bitmap mode, characters animate per channel)
NAME    = CHUCK
OBJECTS = chuckrock.o

include ../../common/player.mk

# the graphics are LZ packed at build time
chuckgfx.h: chuckpat.h chuckcol.h lowercase.h $(ROOT)/tools/lzpack.py
	python3 $(ROOT)/tools/lzpack.py $@ chuckpat=chuckpat.h chuckcol=chuckcol.h lowercase=lowercase.h

$(BUILD)/chuckrock.o: chuckgfx.h
