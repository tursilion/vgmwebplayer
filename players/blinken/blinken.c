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

// brightest ball character, fades by 4 per step down to 0
#define BALL_CHAR 68
#define FADE_STEP 4

// colors for color sets 0-9 (8 chars each)
const unsigned char cols[10] = {
	0x11, 0x41, 0x51, 0x61, 0x81, 0x91, 0xc1, 0x21, 0x31, 0xe2
};

// ball pattern, loaded at every fourth character from 0-68
const unsigned char ball[8] = {
	0x00, 0x3c, 0x7e, 0x7e, 0x7e, 0x7e, 0x3c, 0x00
};

unsigned char linbuf[32];

// write one ball, mirrored horizontally, vertically and both
void ballz(unsigned int pos) {
	unsigned int col = pos & 0x1f;
	unsigned int row = pos & 0x3e0;
	unsigned int icol = 31 - col;
	unsigned int irow = 0x2e0 - row;

	vdpchar(gImage + row + col, BALL_CHAR);
	vdpchar(gImage + row + icol, BALL_CHAR);
	vdpchar(gImage + irow + col, BALL_CHAR);
	vdpchar(gImage + irow + icol, BALL_CHAR);
}

// fade one row of the screen
void fadeRow(unsigned int addr) {
	vdpmemread(addr, linbuf, 32);
	for (unsigned int idx=0; idx<32; ++idx) {
		if (linbuf[idx]) linbuf[idx] -= FADE_STEP;
	}
	vdpmemcpy(addr, linbuf, 32);
}

int main() {
	unsigned char status;
	unsigned int row = 0;

	int x = set_graphics_raw(VDP_SPR_8x8);
	VDP_SET_REGISTER(VDP_REG_COL, COLOR_BLACK);
	vdpmemcpy(gColor, cols, sizeof(cols));
	for (unsigned int ch=0; ch<=BALL_CHAR; ch+=4) {
		vdpmemcpy(gPattern + (ch<<3), ball, 8);
	}
	vdpmemset(gImage, 0, 768);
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
			for (unsigned int idx=0; idx<3; ++idx) {
				if ((songVol[idx]&0x0f) != 0x0f) {
					unsigned int note = songNote[idx];
					note = ((note&0xff)<<4) | ((note&0x0f00)>>8);	// unmangle to 10-bit tone
					ballz(note % 384);
				}
			}
			continue;		// keep the fade out of the music frame
		}

		// no interrupt - fade a row
		fadeRow(gImage + row);
		row += 32;
		if (row >= 768) row = 0;
	}
}
