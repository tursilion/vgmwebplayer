// NAME visualizer - one line on what it shows
// Graphics mode skeleton: play the song, animate from songVol/songNote,
// show the text block, chain to the next song at the end or on space.

#include "vdp.h"
#include "sound.h"
#include "TISNPlay.h"
#include "vgmweb.h"

int main() {
	unsigned char status;
	unsigned int endcount = 0;

	// ---- init (graphics mode: gImage >0000, gColor >0380, gPattern >0800)
	int x = set_graphics_raw(VDP_SPR_8x8);
	VDP_SET_REGISTER(VDP_REG_COL, COLOR_BLACK);
	vdpmemset(gImage, ' ', 768);
	charsetlc();								// font, chars 32-127
	vdpmemset(gColor, 0xF0, 32);				// white on transparent
	// define your own characters from 128 up (color sets 16-31)

	for (unsigned int idx=0; idx<TEXT_LINES; ++idx) {
		show_text_line(idx, 20+idx);			// rows 20-23
	}
	VDP_SET_REGISTER(VDP_REG_MODE1, x);			// display on

	StartSong(SONG_ADDR, 0);

	for (;;) {
		WAIT_VBLANK(status);
		CALL_PLAYER_SN;
		if (check_keys()) next_song();			// space = next song, QUIT resets

		if (songActive & SONGACTIVEACTIVE) {
			for (unsigned int idx=0; idx<3; ++idx) {
				unsigned int vol = songVol[idx] & 0x0f;		// 0 loudest, 15 off
				if (vol != 0x0f) {
					unsigned int note = songNote[idx];
					note = ((note&0xff)<<4) | ((note&0x0f00)>>8);	// 10-bit tone, 111860/note Hz
					// ... animate tone channel idx
				}
			}
			if ((songVol[3] & 0x0f) != 0x0f) {
				unsigned int noise = (songNote[3]>>8) & 0x07;	// bit 2 white, bits 0-1 shift rate
				// ... animate noise
			}
		} else {
			// song over - let the animation settle, then chain
			if (++endcount >= 60) next_song();
		}
	}
}
