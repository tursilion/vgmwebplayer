// Fake FFT visualizer - equalizer bars from the note frequencies
// Each frame all 20 buckets fade, then each audible channel raises the
// bucket for its frequency to its volume. It's for looks, not accuracy.
//
// Bitmap mode, used as a character display so the bars can be colored by
// screen third (red top, yellow middle, green bottom). The bars are drawn
// in pairs across 3 character columns, 10 pixels wide with 2 pixel gaps:
//   column A: left bar  (pixels 1-7)
//   column B: left bar  (pixels 8-10) and right bar (pixels 13-15)
//   column C: right bar (pixels 16-22)
// so A and C need 8 fill levels each and B needs all 9x9 combinations.

#include "vdp.h"
#include "sound.h"
#include "TISNPlay.h"
#include "vgmweb.h"
#include "fftdata.h"

#define BUCKETS     20
#define BAR_ROWS    19              // screen rows 0-18
#define BAR_BOTTOM  18
#define MAX_HEIGHT  (BAR_ROWS*8)    // 152 pixels
#define FADE        8               // pixels, half the pairs each frame
#define RISE        24              // max pixels a bar is drawn rising per frame
#define FIRST_COL   1               // 10 pairs x 3 columns, centered

#define CH_BLANK    128             // B(0,0) - also the blank character
#define CH_B        128             // B(left,right) = CH_B + left*9 + right
#define CH_A        208             // A(level) = CH_A + level, 1-8
#define CH_C        216             // C(level) = CH_C + level, 1-8
#define CH_LAST     224
#define NUM_BARCH   (CH_LAST-CH_BLANK+1)

// bar colors per screen third (foreground on transparent)
const unsigned char thirdColor[3] = {
	COLOR_MEDRED<<4, COLOR_LTYELLOW<<4, COLOR_LTGREEN<<4
};

extern const unsigned char TrueLowerCase[];

unsigned char height[BUCKETS];      // current bar heights in pixels
unsigned char drawn[BUCKETS];       // heights currently on screen

// set up bitmap mode - same as libti99 set_bitmap_raw, without the
// text console support it drags in
static unsigned char bitmapmode(unsigned char sprite_mode) {
	VDP_SET_REGISTER(VDP_REG_MODE1, VDP_MODE1_16K);
	VDP_SET_REGISTER(VDP_REG_MODE0, VDP_MODE0_BITMAP);
	VDP_SET_REGISTER(VDP_REG_SIT, 0x06);	gImage = 0x1800;
	VDP_SET_REGISTER(VDP_REG_CT, 0xFF);		gColor = 0x2000;
	VDP_SET_REGISTER(VDP_REG_PDT, 0x03);	gPattern = 0x0000;
	VDP_SET_REGISTER(VDP_REG_SAL, 0x36);	gSprite = 0x1B00;	vdpmemset(gSprite, 0xd0, 1);
	VDP_SET_REGISTER(VDP_REG_SDT, 0x03);	gSpritePat = 0x1800;
	return VDP_MODE1_16K | VDP_MODE1_UNBLANK | VDP_MODE1_INT | sprite_mode;
}

// write one bar character pattern into all three thirds
static void defchar(unsigned int ch, const unsigned char *pat) {
	vdpmemcpy(gPattern + (ch<<3), pat, 8);
	vdpmemcpy(gPattern + 0x800 + (ch<<3), pat, 8);
	vdpmemcpy(gPattern + 0x1000 + (ch<<3), pat, 8);
}

void fftinit() {
	unsigned char pat[8];

	int x = bitmapmode(VDP_SPR_8x8);
	VDP_SET_REGISTER(VDP_REG_COL, COLOR_BLACK);

	// screen: blank bar characters, then spaces for the text rows
	vdpmemset(gImage, CH_BLANK, BAR_ROWS*32);
	vdpmemset(gImage + BAR_ROWS*32, ' ', 768 - BAR_ROWS*32);

	// bar characters, built from fill levels (filled from the bottom)
	for (unsigned int l=0; l<9; ++l) {
		for (unsigned int r=0; r<9; ++r) {
			for (unsigned int y=0; y<8; ++y) {
				pat[y] = ((y >= 8-l) ? 0xE0 : 0) | ((y >= 8-r) ? 0x07 : 0);
			}
			defchar(CH_B + l*9 + r, pat);
		}
		if (l) {
			for (unsigned int y=0; y<8; ++y) pat[y] = (y >= 8-l) ? 0x7F : 0;
			defchar(CH_A + l, pat);
			for (unsigned int y=0; y<8; ++y) pat[y] = (y >= 8-l) ? 0xFE : 0;
			defchar(CH_C + l, pat);
		}
	}
	for (unsigned int t=0; t<3; ++t) {
		vdpmemset(gColor + t*0x800 + (CH_BLANK<<3), thirdColor[t], NUM_BARCH*8);
	}

	// font for the text, bottom third only (white on transparent)
	vdpmemcpy(gPattern+0x1300, TrueLowerCase, 216);
	gplvdp(0x0018, gPattern+0x1100-1, 64);	// -1 shifts it up to match the lowercase font
	vdpmemset(gColor+0x1000+(' '<<3), COLOR_WHITE<<4, 96*8);

	for (unsigned int idx=0; idx<4; ++idx) {
		show_text_line(idx, 20+idx);
	}

	VDP_SET_REGISTER(VDP_REG_MODE1, x);
}

// outer column characters by fill level (0 = blank)
const unsigned char chA[9] = { CH_BLANK, CH_A+1, CH_A+2, CH_A+3, CH_A+4, CH_A+5, CH_A+6, CH_A+7, CH_A+8 };
const unsigned char chC[9] = { CH_BLANK, CH_C+1, CH_C+2, CH_C+3, CH_C+4, CH_C+5, CH_C+6, CH_C+7, CH_C+8 };

// redraw the character rows of pair p that cover pixels lo to hi-1, with
// the bars at display heights hl and hr
static void drawrows(unsigned int p, unsigned int lo, unsigned int hi, unsigned int hl, unsigned int hr) {
	unsigned int base = lo & ~7;
	// height left above the current row, counts down 8 per row
	int l8 = hl - base;
	int r8 = hr - base;
	unsigned int addr = gImage + (BAR_BOTTOM<<5) + FIRST_COL + p*3 - (base<<2);
	unsigned int n = ((hi - 1) >> 3) - (base >> 3) + 1;
	while (n--) {
		unsigned int l = (l8 <= 0) ? 0 : ((l8 >= 8) ? 8 : l8);
		unsigned int r = (r8 <= 0) ? 0 : ((r8 >= 8) ? 8 : r8);
		VDP_SET_ADDRESS_WRITE(addr);
		VDPWD(chA[l]);
		VDPWD(CH_B + (l<<3) + l + r);
		VDPWD(chC[r]);
		l8 -= 8;
		r8 -= 8;
		addr -= 32;
	}
}

// redraw what changed in a pair of bars. The display climbs at most RISE
// pixels per frame to bound the drawing time. Each bar's changed range is
// drawn on its own, so a tall bar next to a short one doesn't redraw the
// span between them (a row in both ranges is just written twice).
static void drawpair(unsigned int p) {
	unsigned int b = p<<1;
	unsigned int ol = drawn[b], orr = drawn[b+1];
	unsigned int hl = height[b], hr = height[b+1];
	if (hl > ol + RISE) hl = ol + RISE;
	if (hr > orr + RISE) hr = orr + RISE;

	if (hl > ol) drawrows(p, ol, hl, hl, hr);
	else if (hl < ol) drawrows(p, hl, ol, hl, hr);
	if (hr > orr) drawrows(p, orr, hr, hl, hr);
	else if (hr < orr) drawrows(p, hr, orr, hl, hr);

	drawn[b] = hl;
	drawn[b+1] = hr;
}

// raise a bucket to a volume
static void hit(unsigned int b, unsigned int vol) {
	unsigned int h = heightOf[vol & 0x0f];
	if (h > height[b]) height[b] = h;
}

int main() {
	unsigned char status;
	unsigned int endcount = 0;
	unsigned int fadephase = 0;

	fftinit();
	StartSong(SONG_ADDR, 0);

	for (;;) {
		WAIT_VBLANK(status);
		CALL_PLAYER_SN;
		if (check_keys()) next_song();

		// fade half the pairs each frame (alternating), to halve the redraw
		fadephase ^= 2;
		for (unsigned int b=fadephase; b<BUCKETS; b+=4) {
			height[b] = (height[b] > FADE) ? height[b] - FADE : 0;
			height[b+1] = (height[b+1] > FADE) ? height[b+1] - FADE : 0;
		}

		if (songActive & SONGACTIVEACTIVE) {
			// tone channels: bucket by frequency
			for (unsigned int idx=0; idx<3; ++idx) {
				unsigned int vol = songVol[idx];
				if ((vol & 0x0f) != 0x0f) {
					unsigned int note = songNote[idx];
					note = ((note&0xff)<<4) | ((note&0x0f00)>>8);	// unmangle to 10-bit tone
					hit(bucketOf[note>>2], vol);
				}
			}
			// noise: the top buckets, by shift rate
			if ((songVol[3] & 0x0f) != 0x0f) {
				hit(BUCKETS-1 - ((songNote[3]>>8) & 3), songVol[3]);
			}
		} else {
			// song is over - let the bars fall, then chain to the next one
			if (++endcount >= 60) next_song();
		}

		for (unsigned int p=0; p<BUCKETS/2; ++p) {
			drawpair(p);
		}
	}
}
