// Protracker style visualizer - scrolling note data and four fake scopes
//
// The audio is delayed so that notes scroll up from the bottom of the
// display and are heard as they reach the playhead bar in the middle.
// The song has no patterns, so a row is just ROWFRAMES frames of playback,
// showing the first note started in each channel and its volume.
//
// There are two screen image tables. The next scroll position is drawn in the
// hidden one, ROWSTEP rows per frame, and the scroll is just a flip.
//
// The order of work in a frame matters: flip and delayed audio first so they
// are steady, then the scopes to stay ahead of the beam, then the rest.

#include "vdp.h"
#include "sound.h"
#include "TISNPlay.h"
#include "vgmweb.h"
#include "trackdata.h"
#include "tracker.h"

// asm helpers in scope.asm
void scopewave(int vaddr, unsigned int mask, unsigned int edge, int amp);
void scopenoise(int vaddr, const unsigned char *bits, int amp);

struct FRAME delaybuf[DELAYTIME];
unsigned char rows[ROWS][32] __attribute__((aligned(2)));

// attenuation as a tracker volume (hex, 40 is full)
const unsigned char volHex[16] = {
	0x40,0x33,0x28,0x20,0x19,0x14,0x10,0x0d,0x0a,0x08,0x06,0x05,0x04,0x03,0x02,0x00
};
// attenuation as scope height
const unsigned char ampOf[16] = { 14,12,11,10,9,8,7,6,5,4,3,3,2,2,1,0 };

// square waves of 1-5 cycles in 16 pixels, by note number / 8
const unsigned int waveMask[10] = {
	0xff00,0xff00,0xf0f0,0xf0f0,0xe739,0xe739,0xcccc,0xcccc,0xcccc,0xd6b5
};

// note number for a mangled tone word. Counters from 256 up are looked up
// by 4s, which is still several entries per semitone.
static inline unsigned int notenum(unsigned int tone) {
	unsigned int n = ((tone&0x3f)<<4) | ((tone>>8)&0x0f);
	if (n >= 256) n = (n>>2) + 192;
	return noteOf[n];
}

// send one delayed frame to the sound chip. Only triggered tones are written,
// since writing the noise register restarts the noise generator.
static inline void playframe(const struct FRAME *f) {
	for (unsigned int c=0; c<4; ++c) {
		unsigned int x = f->tone[c];
		if (x & 0x8000) {
			SOUND(x>>8);
			if (c != 3) SOUND(x&0xff);
		}
		SOUND(f->vol[c]);
	}
}

// draw all four scopes from the frame being heard
static inline void drawscopes(const struct FRAME *f) {
	static unsigned int seed = 1;
	unsigned int addr = gPattern;

	for (unsigned int c=0; c<4; ++c, addr+=64) {
		unsigned int amp = ampOf[f->vol[c] & 0x0f];
		unsigned int tone = f->tone[c];
		unsigned int note = 0;
		if (c != 3) {
			note = notenum(tone);
			if (note == SILENT_NOTE) amp = 0;
		}
		if (amp == 0) {
			scopewave(addr, 0xffff, 0, 0);
		} else if (c == 3) {
			seed = (seed & 1) ? (seed>>1) ^ 0xb400 : seed>>1;
			scopenoise(addr, noiseBits + (seed & 0x3f), amp);
		} else {
			unsigned int mask = waveMask[note >> 3];
			unsigned int edge;
			// drift by 1/2 to 1 1/2 pixels a frame, depending on the pitch
			phase[c] += 8 + ((tone>>8)&0x0f);
			unsigned int shift = phase[c]>>4;
			__asm__ (
				"mov %2,r0\n\t"
				"andi r0,15\n\t"
				"jeq scr%=\n\t"
				"src %0,0\n"
				"scr%=:\n\t"
				"mov %0,%1\n\t"
				"src %1,1\n\t"
				"xor %0,%1"
				: "+r"(mask), "=&r"(edge) : "r"(shift) : "r0","cc");
			scopewave(addr, mask, edge, amp);
		}
	}
}

// copy one screen row to the hidden screen, at display position r
static void drawrow(unsigned int addr, const unsigned char *p, unsigned int r) {
	if (r == PLAYHEAD) {
		const unsigned int *s = (const unsigned int*)p;
		for (unsigned int *d=hilite; d<&hilite[16]; ) {
			*(d++) = *(s++) + ((HILITE<<8) | HILITE);
		}
		p = (const unsigned char*)hilite;
	}
	vdpcpyfast(addr, p, 32);
}

// store the player's output in the delay buffer and look for new notes
static inline void captureframe(struct FRAME *f, unsigned int active) {
	struct CAPTURE *cap = capture;
	for (unsigned int c=0; c<4; ++c, ++cap) {
		unsigned int tone = songNote[c];
		unsigned int vol = songVol[c];
		songNote[c] = tone & 0x0fff;	// strip the trigger
		if (!active) {
			tone &= 0x0fff;
			vol |= 0x0f;
		}
		f->tone[c] = tone;
		f->vol[c] = vol;

		vol &= 0x0f;
		if (vol != 0x0f) {
			unsigned int note;
			if (c == 3) {
				note = NOISE_NOTE + ((tone>>8) & 7);
			} else {
				note = notenum(tone);
			}
			if (note == SILENT_NOTE) {
				vol = 0x0f;
			} else if ((note != cap->lastnote) || (vol+3 < cap->lastvol)) {
				// a new pitch, or a clear jump in volume
				cap->lastnote = note;
				if (cap->note == NONE) {
					cap->note = note;
					cap->notevol = vol;
				}
			}
		}
		cap->lastvol = vol;
	}
}

// turn the captured data into a screen row
static inline void buildrow(unsigned char *p, unsigned int num) {
	struct CAPTURE *cap = capture;
	p[1] = CH_HEX + (num>>4);
	p[2] = CH_HEX + (num&0x0f);
	p += CHANCOL(0);
	for (unsigned int c=0; c<4; ++c, ++cap, p+=7) {
		unsigned int vol = cap->lastvol;
		unsigned int show = (vol != cap->shownvol);
		if (cap->note != NONE) {
			const unsigned char *t = noteText[cap->note];
			p[0] = t[0];
			p[1] = t[1];
			p[2] = t[2];
			vol = cap->notevol;
			show = 1;
			cap->note = NONE;
		} else {
			p[0] = CH_DASH;
			p[1] = CH_DASH;
			p[2] = CH_DASH;
		}
		if (show) {
			unsigned int v = volHex[vol];
			p[4] = CH_HEX + (v>>4);
			p[5] = CH_HEX + (v&0x0f);
			cap->shownvol = vol;
		} else {
			p[4] = CH_DASH;
			p[5] = CH_DASH;
		}
	}
}

int main() {
	unsigned char status;
	unsigned int endcount = 0;
	unsigned int frame = 0;         // frame in the current row
	unsigned int rownum = 0;        // 00-3F like a pattern
	unsigned int oldest = 0;        // oldest row in the ring, next to be replaced
	unsigned int hidden = SCREEN2;  // screen image being drawn
	unsigned int flip = 0;          // hidden screen is ready
	unsigned int drawr = 0;         // next row to draw, its address and data
	unsigned int drawaddr = SCREEN2 + (FIRST_ROW<<5);
	const unsigned char *drawp = rows[1];
	struct FRAME *f = delaybuf;

	trackerinit();

	StartSong(SONG_ADDR, 0);
	// mute the player's own output, we play it later from the delay buffer
	songNote[3] |= SONGACTIVEMUTE1 | SONGACTIVEMUTE2 | SONGACTIVEMUTE3 | SONGACTIVEMUTE4;

	for (;;) {
		WAIT_VBLANK(status);
		if (flip) {
			VDP_SET_REGISTER(VDP_REG_SIT, hidden>>10);
			hidden ^= SCREEN1^SCREEN2;
			drawaddr = hidden + (FIRST_ROW<<5);
			flip = 0;
		}
		playframe(f);
		drawscopes(f);

		// all but the last row, which is still being captured
		for (unsigned int i=0; (i<ROWSTEP) && (drawr<ROWS-1); ++i) {
			drawrow(drawaddr, drawp, drawr);
			++drawr;
			drawaddr += 32;
			drawp += 32;
			if (drawp == rows[ROWS]) drawp = rows[0];
		}

		if (check_keys()) next_song();
		CALL_PLAYER_SN;

		unsigned int active = songActive & SONGACTIVEACTIVE;
		captureframe(f, active);
		if (++f == &delaybuf[DELAYTIME]) f = delaybuf;

		if (++frame == ROWFRAMES) {
			frame = 0;
			buildrow(rows[oldest], rownum);
			drawrow(drawaddr, rows[oldest], ROWS-1);
			flip = 1;
			rownum = (rownum+1) & 0x3f;
			if (++oldest == ROWS) oldest = 0;
			// next time starts one row later
			drawr = 0;
			drawp = rows[(oldest == ROWS-1) ? 0 : oldest+1];
		}

		// song over - let the delayed audio play out, then chain
		if (!active) {
			if (++endcount >= DELAYTIME+60) next_song();
		}
	}
}
