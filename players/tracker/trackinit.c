// Startup code for the tracker visualizer. The functions are INITONLY: they
// load into the stack area and are gone once the player is running.

#include "vdp.h"
#include "vgmweb.h"
#include "tracker.h"

const unsigned char glyphs[] = "ABCDEFG#-0123456789NP   0123456789ABCDEF |-     ";
const unsigned char headGlyphs[] = " TONEIS123";
const unsigned char headText[4][7] = { "TONE 1", "TONE 2", "TONE 3", "NOISE " };

const unsigned char scopeColor[4] = {
	COLOR_LTGREEN<<4, COLOR_LTYELLOW<<4, COLOR_CYAN<<4, COLOR_LTRED<<4
};
// color sets 16-29
const unsigned char trackColor[14] = {
	0xf0,0xf0,0xf0,		// notes: white
	0x70,0x70,			// volume and row number: cyan
	0x40,				// bars and dashes: dark blue
	0x1e,0x1e,0x1e,		// playhead: on gray
	0x4e,0x4e,
	0x4e,
	0x14,0x14			// header: black on dark blue
};

// set up graphics mode - same as libti99 set_graphics_raw, without the
// text console support it drags in
static INITONLY unsigned char graphicsmode(unsigned char sprite_mode) {
	VDP_SET_REGISTER(VDP_REG_MODE1, VDP_MODE1_16K);
	VDP_SET_REGISTER(VDP_REG_MODE0, 0);
	VDP_SET_REGISTER(VDP_REG_SIT, 0x00);	gImage = 0x0000;
	VDP_SET_REGISTER(VDP_REG_CT, 0x0E);		gColor = 0x0380;
	VDP_SET_REGISTER(VDP_REG_PDT, 0x01);	gPattern = 0x0800;
	VDP_SET_REGISTER(VDP_REG_SAL, 0x06);	gSprite = 0x0300;	vdpmemset(gSprite, 0xd0, 1);
	VDP_SET_REGISTER(VDP_REG_SDT, 0x00);	gSpritePat = 0x0000;
	return VDP_MODE1_16K | VDP_MODE1_UNBLANK | VDP_MODE1_INT | sprite_mode;
}

// copy a font character's pattern
static INITONLY void copychar(unsigned int from, unsigned int to) {
	unsigned char pat[8];
	vdpmemread(gPattern + (from<<3), pat, 8);
	vdpmemcpy(gPattern + (to<<3), pat, 8);
}

// draw everything that doesn't move on one of the screens (and leave gImage there)
static INITONLY void drawstatic(unsigned int screen) {
	const unsigned char *p;
	gImage = screen;
	vdpmemset(gImage, CH_BLANK, 768);

	// header, and the scopes: 2x4 characters by columns, repeated 3 times
	vdpmemset(gImage + (4<<5), CH_HEAD, 32);
	for (unsigned int c=0; c<4; ++c) {
		unsigned int addr = gImage + CHANCOL(c);
		for (unsigned int row=0; row<4; ++row) {
			for (unsigned int col=0; col<6; ++col) {
				vdpchar(addr + (row<<5) + col, (c<<3) + ((col&1)<<2) + row);
			}
		}
		for (unsigned int col=0; col<6; ++col) {
			unsigned int g = 0;
			for (p=headGlyphs; *p != headText[c][col]; ++p) ++g;
			vdpchar(addr + (4<<5) + col, CH_HEAD+g);
		}
	}

	for (unsigned int r=0; r<ROWS; ++r) {
		vdpmemcpy(gImage + ((FIRST_ROW+r)<<5), rows[r], 32);
	}
	for (unsigned int i=0; i<TEXT_LINES; ++i) {
		show_text_line(i, 20+i);
	}
}

INITONLY void trackerinit(void) {
	int x = graphicsmode(VDP_SPR_8x8);
	VDP_SET_REGISTER(VDP_REG_COL, COLOR_BLACK);
	charsetlc();

	// tracker characters, copied from the font (except for the bars)
	for (unsigned int i=0; i<48; ++i) {
		copychar(glyphs[i], CH_NOTE+i);
		copychar(glyphs[i], CH_NOTE+HILITE+i);
	}
	vdpmemset(gPattern + (CH_BAR<<3), 0x10, 8);
	vdpmemset(gPattern + ((CH_BAR+HILITE)<<3), 0x10, 8);
	for (unsigned int i=0; headGlyphs[i]; ++i) copychar(headGlyphs[i], CH_HEAD+i);

	vdpmemset(gPattern, 0, 32*8);
	vdpmemset(gColor, 0xf0, 32);
	vdpmemcpy(gColor, scopeColor, 4);
	vdpmemcpy(gColor+16, trackColor, 14);

	// empty rows
	for (unsigned int r=0; r<ROWS; ++r) {
		for (unsigned int i=0; i<32; ++i) {
			rows[r][i] = CH_BLANK;
		}
		for (unsigned int i=3; i<32; i+=7) {
			rows[r][i] = CH_BAR;
		}
	}

	drawstatic(SCREEN2);
	drawstatic(SCREEN1);

	// silence in the delay buffer
	for (unsigned int i=0; i<DELAYTIME; ++i) {
		for (unsigned int c=0; c<4; ++c) {
			delaybuf[i].tone[c] = 0;
			delaybuf[i].vol[c] = 0x9f + (c<<5);
		}
	}
	for (unsigned int c=0; c<4; ++c) {
		capture[c].lastnote = NONE;
		capture[c].note = NONE;
		capture[c].lastvol = 0x0f;
		capture[c].shownvol = 0x0f;
		phase[c] = 0;
	}

	VDP_SET_REGISTER(VDP_REG_MODE1, x);
}
