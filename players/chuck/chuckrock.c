// Chuck Rock based visualizer
// gfx converted by Tursi, owned by probably too many people

#include "vdp.h"
#include "sound.h"
#include "TISNPlay.h"
#include "vgmweb.h"
#include "chuckrock.h"

// chuckpat.h and chuckcol.h, LZ packed at build time (tools/lzpack.py)
#include "chuckgfx.h"


// which characters of the image belong to each frame, 2 bits per cell
// (4 cells per byte, leftmost in the high bits): 0 = blank, 1 = frame 1
// only, 2 = both frames (frame 2 replaces these)
const unsigned char filter[10][8] INITONLY = {
	{ 0x00,0x00,0x25,0x20,0x00,0x00,0x00,0x00 },
	{ 0x05,0x00,0x25,0x68,0x00,0x00,0x01,0x50 },
	{ 0x05,0x45,0x69,0x69,0x50,0x2a,0x01,0x50 },
	{ 0x15,0x45,0x6a,0x69,0x54,0x2a,0x41,0x54 },
	{ 0x45,0x41,0x55,0x55,0x41,0xaa,0x41,0x5a },
	{ 0xa5,0x41,0x55,0x55,0x42,0xaa,0x42,0xaa },
	{ 0xaa,0x81,0x55,0x55,0x40,0x9a,0x42,0xa4 },
	{ 0x1a,0x81,0x55,0x55,0x40,0x5a,0x41,0x90 },
	{ 0x16,0x90,0x55,0x55,0x40,0x2a,0x00,0x50 },
	{ 0x15,0x51,0x55,0x55,0x40,0x15,0x00,0x50 }
};


// VRAM scratch for unpacking the graphics: middle third color entries for
// characters that are never shown, running into the bottom third colors,
// which are filled after (placement writes stop below >2C90)
#define SCRATCH 0x2CA0

// unpack an lzpack.py stream into VRAM. Back references are read from the
// VRAM already written, so no CPU buffer is needed. Init only, speed is fine.
static void unlz(const unsigned char *src, unsigned int out, unsigned int len) {
	unsigned int end = out + len;
	while (out < end) {
		unsigned int t = *(src++);
		if (t < 0x80) {
			++t;
			vdpmemcpy(out, src, t);
			src += t;
			out += t;
		} else {
			unsigned int from = out - 1 - *(src++);
			t = (t & 0x7f) + 3;
			while (t--) {
				vdpchar(out++, vdpreadchar(from++));
			}
		}
	}
}

// place the unpacked characters (in SCRATCH) into the pattern or color table
static void placechars(unsigned int base) {
	unsigned char buf[8];
	// Unfortunately, the two frames combined give 258 characters,
	// so we have to be aware of the split between the top third and the second third
	// the image is 10 lines high, so we put 5 lines in each third
	int nChar=0;		// displayed char (will pre-increment)
	int nOffset=0;		// offset in the unpacked data
	int nVRAMOff=8;		// VRAM offset
	vdpmemset(base, 0, 8);		// char 0 is a space

	for (int nFrame=0; nFrame<2; nFrame++) {
		for (int idx=0; idx<10; idx++) {
			for (int c=0; c<32; c++) {
				unsigned int f = (filter[idx][c>>2] >> ((3-(c&3))<<1)) & 3;
				if (((nFrame==0)&&(f)) || ((nFrame==1)&&(f==2))) {
					// we have a valid character!
					++nChar;			// increment the character index
					vdpmemread(SCRATCH+nOffset, buf, 8);
					vdpmemcpy(base+nVRAMOff, buf, 8);		// copy the data
					vdpscreenchar(((idx+3)<<5)+c,nChar);	// put the char on screen
					nOffset+=8;
					nVRAMOff+=8;
				}
			}
			if (idx==4) {
				if (nFrame) {
					nVRAMOff=0xB80;		// restart on the next character set
					nChar=111;
				} else {
					nVRAMOff=0x808;		// restart on the next character set
					vdpmemset(base+0x800, 0, 8);
					nChar=0;
				}
			}
		}

		// handle frame 2
		nChar=86;			// displayed char (will pre-increment)
		nVRAMOff=0x2B8;		// VRAM offset
	}
}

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

void chuckinit() {
	int x = bitmapmode(VDP_SPR_8x8);		// set graphics mode
	VDP_SET_REGISTER(VDP_REG_COL,COLOR_BLACK);	// set background color black

	// initialize the screen image table - rather than normal bitmap,
	// we are treating it as a high color character display
	vdpmemset(gImage, 0, 512);

	// the third block is for text (so, space characters)
	vdpmemset(gImage+512, 32, 256);

	// unpack and place chuck's patterns, then his colors
	unlz(chuckpat_lz, SCRATCH, CHUCKPAT_SIZE);
	placechars(gPattern);
	unlz(chuckcol_lz, SCRATCH, CHUCKCOL_SIZE);
	placechars(gColor);

	// load the character set to bank three of the bitmap screen (and default the colors)
	// (after unpacking - the color fill overwrites the scratch area)
	unlz(lowercase_lz, gPattern+0x1300, LOWERCASE_SIZE);
	gplvdp(0x0018, gPattern+0x1100-1, 64);	// the rest of the character set (-1 is a hacky way to shift them up by one to match the lowercase font)
	// set the color table for the lower third to white on black
	vdpmemset(gColor+0x1000, 0xf0, 0x800);

	VDP_SET_REGISTER(VDP_REG_MODE1,x);		// enable the display
}

// animation per character. Both frames draw the same runs of screen
// positions, just with different starting characters.
// note they assume that the base graphics are drawn and update only the
// ones that actually change!
struct ANIMRUN {
	unsigned char row, col, cnt;
	unsigned char ch[2];		// first character for frame 1 and frame 2
};

const struct ANIMRUN animruns[] = {
	// chuck rock (channel 0)
	{ 5,21,3, {31,96} },  { 6,21,3, {54,104} }, { 7,20,4, {77,107} }, { 8,19,5, {16,114} },
	{ 9,20,1, {42,129} }, { 9,22,2, {44,130} }, { 10,22,2, {67,138} }, { 11,21,3, {87,143} },
	// dino (channel 1)
	{ 8,0,2, {1,112} },   { 9,0,5, {27,124} },  { 10,2,3, {52,135} }, { 11,3,2, {75,141} },
	// ophelia (channel 2)
	{ 7,30,2, {85,111} }, { 8,27,5, {22,119} }, { 9,27,3, {47,132} }, { 10,28,1, {71,140} },
	// gary gritter (channel 3)
	{ 3,9,1, {1,87} },    { 3,13,1, {4,88} },   { 4,9,1, {7,89} },    { 4,13,2, {11,90} },
	{ 5,9,2, {22,92} },   { 5,13,2, {26,94} },  { 6,9,3, {44,99} },   { 6,13,2, {48,102} },
};
// first run for each channel, plus the end
const unsigned char animstart[5] = { 0, 8, 12, 16, 24 };

void animate(unsigned int chan, unsigned int frame) {
	for (unsigned int idx=animstart[chan]; idx<animstart[chan+1]; ++idx) {
		const struct ANIMRUN *p = &animruns[idx];
		vdpwritescreeninc(VDP_SCREEN_POS(p->row, p->col), p->ch[frame], p->cnt);
	}
}

int main() {
	unsigned char nOldVol[4], nState[4];
	unsigned int nOldVoice[4];
	unsigned char status;

	chuckinit();

	// text block rows (lines 0-3)
	show_text_line(0, 17);
	show_text_line(1, 19);
	show_text_line(2, 20);
	show_text_line(3, 22);

	for (int idx=0; idx<4; idx++) {
		nOldVol[idx]=0xff;
		nOldVoice[idx]=0;
		nState[idx]=0;
	}

	StartSong(SONG_ADDR,0);

	// main play loop
	while (songActive&SONGACTIVEACTIVE) {
		WAIT_VBLANK(status);
		CALL_PLAYER_SN;
		if (check_keys()) next_song();

		// tone channels animate on every new note. The player sets the
		// command nibble on a trigger; we strip it after so that a repeat
		// of the same note still counts as a change.
		for (int idx=0; idx<3; idx++) {
			unsigned int note = songNote[idx];
			if (note != nOldVoice[idx]) {
				nState[idx]=!nState[idx];
				animate(idx, nState[idx]);		// chuck, dino, ophelia
			}
			note &= 0x0fff;
			songNote[idx] = note;
			nOldVoice[idx] = note;
		}

		// noise animates gary when it gets louder
		{
			unsigned char vol = songVol[3]&0x0f;
			if (vol < nOldVol[3]) {
				nState[3]=!nState[3];
				animate(3, nState[3]);			// gary
			}
			nOldVol[3]=vol;
		}
	}

	mute_sound();

	// short pause, then chain to the next song
	for (int idx=0; idx<60; idx++) {
		WAIT_VBLANK(status);
		if (check_keys()) next_song();
	}

	next_song();
}
