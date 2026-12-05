// Blinkenlights visualizer - C port of blinkenlights.a99 (based on 680Rock)
// Each tone channel drops a ball on the screen (mirrored four ways) at a
// position based on its frequency. In the time left over each frame, the
// screen fades one row at a time by stepping each ball down to dimmer
// characters until it reaches 0 (black).
// The original has no text, and its ball characters overlap the font, so
// the text block is not shown here.

#include "vdp.h"
#include "sound.h"
#include "TISNPlay.h"
#include "vgmweb.h"

// brightest ball character, fades by 4 per step down till out of color set
#define BALL_CHAR1 (152)
#define BALL_CHAR2 (176)
#define BALL_CHAR3 (192)
#define FADE_STEP 4

// colors for color sets 16-24 (8 chars each)
const unsigned char cols[9] = {
//  128   136   144   152   160   168   176   184   192
//  black red   red   red   grn   grn   grn   blue  blue
	0x11, 0x41, 0x51, 0x61, 0x81, 0x91, 0xc1, 0x21, 0x31
};

// ball pattern, loaded at every fourth character from 128-196
const unsigned char ball[8] = {
	0x00, 0x3c, 0x7e, 0x7e, 0x7e, 0x7e, 0x3c, 0x00
};

// lookup table for fast fades that preserves most of the ASCII set in case we hit it
// made with blassic:
//     10 FOR a=0 TO 255
//     20 b=a
//     30 IF a>131 AND a<=192 THEN b=a-4 : rem normal fadeout
//     40 IF a>126 AND a<132 THEN b=128 : rem in case of buggy overshoot
//     42 if a=184 then b=128 : rem end of blue
//     44 if a=160 then b=128 : rem end of green
//     50 PRINT b;",";
//     60 NEXT
//
const unsigned char fadeout[256] = {
0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,48,49,50,51,52,53,54,55,56,57,58,59,60,61,62,63,64,65,66,67,68,69,70,71,72,73,74,75,76,77,78,79,80,81,82,83,84,85,86,87,88,89,90,91,92,93,94,95,96,97,98,99,100,101,102,103,104,105,106,107,108,109,110,111,112,113,114,115,116,117,118,119,120,121,122,123,124,125,126,128,128,128,128,128,128,129,130,131,132,133,134,135,136,137,138,139,140,141,142,143,144,145,146,147,148,149,150,151,128,153,154,155,156,157,158,159,160,161,162,163,164,165,166,167,168,169,170,171,172,173,174,175,128,177,178,179,180,181,182,183,184,185,186,187,188,193,194,195,196,197,198,199,200,201,202,203,204,205,206,207,208,209,210,211,212,213,214,215,216,217,218,219,220,221,222,223,224,225,226,227,228,229,230,231,232,233,234,235,236,237,238,239,240,241,242,243,244,245,246,247,248,249,250,251,252,253,254,255};

unsigned char linbuf[32];

// write one ball, mirrored horizontally, vertically and both
void ballz(unsigned int pos, unsigned int chr) {
	unsigned int col = pos & 0x1f;
	unsigned int row = pos & 0x3e0;
	unsigned int icol = 31 - col;
	unsigned int irow = 0x2e0 - row;
	if (row == 0) row=32;

	vdpchar(gImage + row + col, chr);
	vdpchar(gImage + row + icol, chr);
	if (irow >= 23*32) return;  // protect the title line
	vdpchar(gImage + irow + col, chr);
	vdpchar(gImage + irow + icol, chr);
}

// fade one row of the screen
void fadeRow(unsigned int addr) {
	vdpmemread(addr, linbuf, 32);
	for (unsigned int idx=0; idx<32; ++idx) {
		linbuf[idx] = fadeout[linbuf[idx]];
	}
	vdpmemcpy(addr, linbuf, 32);
}

int main() {
	unsigned char status;
	unsigned int row = 0;

	int x = set_graphics_raw(VDP_SPR_8x8);
	VDP_SET_REGISTER(VDP_REG_COL, COLOR_BLACK);
	vdpmemcpy(gColor+16, cols, sizeof(cols));
	vdpmemset(gColor, 0xe1, 16);
	charsetlc();
	// color set 16 still has the ball defined, but the colors are black on black
	for (unsigned int ch=128; ch<=BALL_CHAR3; ch+=4) {
		vdpmemcpy(gPattern + (ch<<3), ball, 8);
	}
	vdpmemset(gImage, 128, 768);
	vdpmemcpy(gImage+23*32, (unsigned char*)0xff80, 32);    // just the song title
	VDP_SET_REGISTER(VDP_REG_MODE1, x);

	StartSong(SONG_ADDR, 0);

	for (;;) {
		if (vblank_pending()) {
			status = VDPST();		// clear the interrupt
			CALL_PLAYER_SN;
			if (check_keys()) next_song();

			if (!(songActive&SONGACTIVEACTIVE)) {
				next_song();
			}

			// a ball for each audible tone channel, on the top half of the
			// screen (frequency mod 384), mirrored to the rest
            if ((songVol[0]&0x0f) != 0x0f) {
                unsigned int note = songNote[0];
                note = ((note&0xff)<<4) | ((note&0x0f00)>>8);	// unmangle to 10-bit tone
                ballz(note % 384, BALL_CHAR1);
            }
            if ((songVol[1]&0x0f) != 0x0f) {
                unsigned int note = songNote[1];
                note = ((note&0xff)<<4) | ((note&0x0f00)>>8);	// unmangle to 10-bit tone
                ballz(note % 384, BALL_CHAR2);
            }
            if ((songVol[2]&0x0f) != 0x0f) {
                unsigned int note = songNote[2];
                note = ((note&0xff)<<4) | ((note&0x0f00)>>8);	// unmangle to 10-bit tone
                ballz(note % 384, BALL_CHAR3);
            }
			continue;		// keep the fade out of the music frame
		}

		// no interrupt - fade a row
		fadeRow(gImage + row);
		row += 32;
		if (row >= 768-32) row = 0;     // protect the title line
	}
}
