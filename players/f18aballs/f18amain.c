// Fourth musical animation - Tursi 2020
// F18A side from 2026

// uses libti99
#include "vdp.h"
#include "f18a.h"
#include "ani1.c"

// has to match on both programs
// 8 bytes of songNote, 4 bytes of songVol, 1 byte of shutdown request
#define GPUINTERFACE 0x03a0
    #define songNote     ((volatile unsigned int*)(GPUINTERFACE+0))
    #define songVol      ((volatile unsigned char*)(GPUINTERFACE+8))
// these notes are for the strike
    #define GPUHitNote  ((volatile unsigned int*)(GPUINTERFACE+12))
    #define GPUHitVol   ((volatile unsigned char*)(GPUINTERFACE+20))
// set this to make the GPU idle
    #define GPUShutdown  ((volatile unsigned char*)(GPUINTERFACE+24))

// replace some F18A functions cause we are local now
#define gPattern   0x800
#define gSpritePat 0x800
#define gImage     0x000
#define gSprite    0x300
#define gColor     0x380
#define vdpscreenchar(off, c) (*((unsigned char*)gImage + off)) = (c)
#define vdpmemcpy(dest, src, cnt) memcpy((unsigned char*)(dest), (src), (cnt))
#define vdpmemset(dest, ch, cnt) memset((unsigned char*)(dest), (ch), (cnt))
#undef VDP_WAIT_VBLANK_CRU
#undef VDP_CLEAR_VBLANK
#undef VDP_INT_DISABLE
#define VDP_WAIT_VBLANK_CRU while ((*(volatile unsigned char*)0x7000) != 192) { if (*GPUShutdown) __asm__("IDLE"); } while ((*(volatile unsigned char*)0x7000) == 192) { }
#define VDP_CLEAR_VBLANK
#define VDP_INT_DISABLE
// regs are bytes at 0x6000
#undef VDP_SET_REGISTER
#define VDP_SET_REGISTER(idx,val) *((volatile unsigned char*)(0x6000+idx))=(val)

// WARNING: this loader can't do initialized data
// all variable init needs to be in code
// (initialized data does work now: crt0_gpu.asm and gpu.ld put it in the
// image the CPU copies to >1000, and clear bss)

// no library is linked on the GPU side, so local versions of what libti99
// provided - VDP RAM is plain memory here
#define vdpchar(adr, ch) (*((volatile unsigned char*)(adr)) = (ch))

void *memset(void *dest, int ch, unsigned int cnt) {
	unsigned char *p = dest;
	while (cnt--) *p++ = ch;
	return dest;
}

void *memcpy(void *dest, const void *src, unsigned int cnt) {
	unsigned char *p = dest;
	const unsigned char *q = src;
	while (cnt--) *p++ = *q++;
	return dest;
}

// same registers as libti99 set_graphics_raw: image >0000, color >0380,
// patterns >0800, sprites >0300, sprite patterns >0800. Returns the value
// for VDP_REG_MODE1 to turn the display on.
unsigned char set_graphics_raw(unsigned char sprite_mode) {
	VDP_SET_REGISTER(VDP_REG_MODE1, VDP_MODE1_16K);	// blank
	VDP_SET_REGISTER(VDP_REG_MODE0, 0);
	VDP_SET_REGISTER(VDP_REG_SIT, 0x00);
	VDP_SET_REGISTER(VDP_REG_CT, 0x0e);
	VDP_SET_REGISTER(VDP_REG_PDT, 0x01);
	VDP_SET_REGISTER(VDP_REG_SAL, 0x06);
	VDP_SET_REGISTER(VDP_REG_SDT, 0x01);
	return VDP_MODE1_16K | VDP_MODE1_UNBLANK | VDP_MODE1_INT | sprite_mode;
}

#define FIRST_TONE_CHAR 2
#define FIRST_DRUM_CHAR 178
#define FIRST_TONE_COLOR 0
#define FIRST_DRUM_COLOR 22

#define SPRITE_OFF 193

// this has to match what the CPU is doing for the ending to look right
#define DELAYTIME 90

// ball arc gravity in 1/64 pixel per frame per frame. Higher is a higher
// arc, with the same flight time (it lands after d+1 frames either way)
#define ARC_GRAVITY 7

// VDP memory map
//  0000-03ff   Screen Image Table
//  0300-037f   Sprite table
//  0380-039f   Color table
//  03a0-07ff   GPU interface
//  0800-0fff   Sprite and Tile pattern tables
//  1000-1bff   24 sprite tables, one per character row (0x80 each)
//  1c00-3be3   GPU program, data and bss (disk buffers from 3be4)
//  4000-47ff   GPU stack

// MUST be power of 2
#define MAX_SPRITES 256
struct SPRITE {
	// hardware struct - order matters
	unsigned char y,x;
	unsigned char ch,col;
};

// the virtual sprite list - every frame it is sorted into the per-row
// sprite tables below. Word aligned so the entries can be copied as words.
struct SPRITE spritelist[MAX_SPRITES] __attribute__((aligned(2)));

// One hardware sprite table per character row: table n holds every sprite
// that can show on pixel rows n*8 to n*8+7. A sprite is 8 rows tall, so it
// goes in the table for its row and the next one. The tables are switched
// with VDP register 5 (address/0x80) as the beam goes down the screen.
#define SPRTABLES   0x1000
#define SPRTABLE(n) ((unsigned int*)(SPRTABLES + ((n)<<7)))
#define NUMTABLES   24

// Next free entry in each table, pointing one entry (two words) PAST it, so
// a table is full when the pointer reaches the next 0x80 boundary: 32 sprites
#define SCANLINE    (*(volatile unsigned char*)0x7000)
unsigned int *tabnext[NUMTABLES];

struct SPRPATH {
	unsigned int delay;
	int xstep,ystep,zstep;
	unsigned int x,y;
	int z;
} sprpath[MAX_SPRITES];

// we also work with the real color table
#define colortab ((volatile unsigned char*)0x380)

unsigned char nOldVol[4];
unsigned int nOldVoice[4];

int main() {
	int nextSprite = 0;
	
	// zero our interface
	memset((void*)GPUINTERFACE, 0, 25);

	// init the screen
	{
		int x = set_graphics_raw(VDP_SPR_8x8);	// set graphics mode with 8x8 sprites
		vdpmemset(gColor, 0x10, 32);			// all colors to black on transparent
		vdpmemset(gPattern, 0, 8);				// char 0 is blank
		vdpmemset(gImage, 0, 22*32);			// clear screen to char 0, except the
												// CPU already put text on rows 22-23
		vdpchar(gSprite, 0xd0);					// all sprites disabled
		VDP_SET_REGISTER(VDP_REG_COL, COLOR_CYAN);	// background color
		VDP_SET_REGISTER(F18A_REG_MAXSPR, 32);          // allow all 32 sprites per line

        // preload the buffer with mutes
        for (int idx=0; idx<4; ++idx) {
            nOldVol[idx]=0xff;
            nOldVoice[idx]=0;
        }

		// set up the characters. each of the first 30 color sets
		// are one target (to make lighting them easy)
		// Each graphic is 6 chars, so we will skip the first 2
		// for now (to let char 0 be blank)
		// that leaves the last 16 chars plus 2 per target for text.
		// The CPU has already defined the characters its text needs in
		// those (show_ball_text() in balltext.asm), from the top down,
		// so don't touch them here. We live with the occasional color
		// flash...
		for (int idx = 2; idx < 178; idx += 8) {
			vdpmemcpy(gPattern+(idx*8), tonehit, 6*8);
		}
		for (int idx = 178; idx < 242; idx += 8) {
			vdpmemcpy(gPattern+(idx*8), drumhit, 6*8);
		}
		// ball sprite on 1
		vdpmemcpy(gPattern+8, ballsprite, 8);

		// now draw the graphics
		// Probably need some background frames, like a scaffold
		for (int idx=0; idx<22; idx++) {
			int r=tones[idx*2];
			int c=tones[idx*2+1];
			int ch=idx*8+FIRST_TONE_CHAR;

			vdpscreenchar(VDP_SCREEN_POS(r-1,c-1), ch);
			vdpscreenchar(VDP_SCREEN_POS(r,c-1), ch+1);

			vdpscreenchar(VDP_SCREEN_POS(r-1,c), ch+2);
			vdpscreenchar(VDP_SCREEN_POS(r,c), ch+3);

			vdpscreenchar(VDP_SCREEN_POS(r-1,c+1), ch+4);
			vdpscreenchar(VDP_SCREEN_POS(r,c+1), ch+5);
		}

		for (int idx=0; idx<8; idx++) {
			int r=drums[idx*2];
			int c=drums[idx*2+1];
			int ch=idx*8+FIRST_DRUM_CHAR;

			vdpscreenchar(VDP_SCREEN_POS(r,c-1), ch);
			vdpscreenchar(VDP_SCREEN_POS(r+1,c-1), ch+1);

			vdpscreenchar(VDP_SCREEN_POS(r,c), ch+2);
			vdpscreenchar(VDP_SCREEN_POS(r+1,c), ch+3);

			vdpscreenchar(VDP_SCREEN_POS(r,c+1), ch+4);
			vdpscreenchar(VDP_SCREEN_POS(r+1,c+1), ch+5);
		}

		VDP_SET_REGISTER(VDP_REG_MODE1, x);		// enable the display
	}

    // put all sprites offscreen
	for (int idx=0; idx<MAX_SPRITES; idx++) {
		spritelist[idx].y=SPRITE_OFF;
		spritelist[idx].ch=1;
	}

	for (;;) {
//		VDP_WAIT_VBLANK_CRU;		// waits for scanline 192 (we probably don't need to wait anymore thanks to the scanline code at the bottom)

		// implement frame
		for (int idx=0; idx<4; idx++) {
            // tone data is no longer byte swapped
			unsigned int x = songNote[idx];

			// trigger animation
			if (idx != 3) {
				// de-swizzle the note to get frequency code
				x=((x<<4)&0x03f0)|((x>>8)&0x0f);
			}

			// do nothing if muted channel
			int targ = -1;
			if (((songVol[idx]&0x0f) < 0x0f)) {
				if (idx == 3) {
					targ=((x>>8)&0x07)+FIRST_DRUM_COLOR;
				} else {
					targ=tonetarget[x] + FIRST_TONE_COLOR;
				}

				if ((songVol[idx]+4 < nOldVol[idx])||(targ!=nOldVoice[idx])) {
					// trigger new ball (if available - we let them finish)
					unsigned int y = nextSprite++;
                    nextSprite &= (MAX_SPRITES-1);  // wraparound
					struct SPRITE *ps = &spritelist[y];
					struct SPRPATH *pp = &sprpath[y];
					if (ps->y == SPRITE_OFF) {
						// find target and source - this could steal delayed sprites...
						int tx,ty;
						int sx,sy;
						if (idx == 3) {
							int p = ((x>>8)&0x07)*2;
							tx=drums[p+1]*8;
							ty=drums[p]*8;
						} else {
							int p = tonetarget[x] * 2;
							tx=tones[p+1]*8;
							ty=tones[p]*8-4;
						}
                        // source at the middle
						sx=124;
						sy=15*8;

						// fill in the path data (12.4 fixed point)
						// paths are not pre-calculated - we calculate them here
						// calculate distance and delay - total time is DELAYTIME
						// a bit wasteful we have to cue the ball up but not launch it,
						// but I guess that's okay
						{
							int d;

							if (tx >= sx) {
								d = tx-sx;
							} else {
								d = sx-tx;
							}
							if (ty >= sy) {
								d += ty-sy;
							} else {
								d += sy-ty;
							}
							// now we have a+b=d, not quite a^2+b^2=c^2, but close enough
							// d is the flight time in frames: one frame per pixel of
							// distance (was d>>2 for DELAYTIME=30, d>>3 for 15)
							if (d > DELAYTIME) d=DELAYTIME;
							if (d == 0) d=1;	// target under the source - avoid divide by zero
							pp->delay = DELAYTIME-d;
							if (pp->delay == 0) {
								ps->y=SPRITE_OFF+1;	// prepare to show on first frame
							}

							// work around signed divide issues
							if (tx >= sx) {
								pp->xstep = ((tx-sx)<<4) / d;
							} else {
								pp->xstep = -(((sx-tx)<<4) / d);
							}
							if (ty >= sy) {
								pp->ystep = ((ty-sy)<<4) / d;
							} else {
								pp->ystep = -(((sy-ty)<<4) / d);
							}
							// z (height) is in 1/64 pixels, gravity is ARC_GRAVITY/64
							// pixel per frame. Half time up, half time down, so it lands
							// after d frames whatever the gravity. The peak is
							// ARC_GRAVITY*d*d/512 pixels: 113 at d=90 with 7
							pp->zstep = -((ARC_GRAVITY*d)/2);
							pp->x = (sx<<4);
							pp->y = (sy<<4);
							pp->z = 0;

							ps->col=colorchan[idx]>>4;
						}
					} 
				}
			}

			// remember these values
			nOldVol[idx]=songVol[idx];
			nOldVoice[idx]=targ;
		}

        // the colors are based on the hit values
		{
			static int lastFade = 0;
			if (lastFade == 32) lastFade=0;
			for (int idx=0; idx<4; ++idx) {
				colortab[lastFade]=colorfade[colortab[lastFade]>>4];
				++lastFade;
			}

			// play it out (and set any fresh colors)
			for (int idx=0; idx<3; idx++) {
				// tone is in correct order here
				unsigned int x = GPUHitNote[idx];

				if ((GPUHitVol[idx]&0x0f) < 0x0f) {
					// de-swizzle the note
					x=((x<<4)&0x03f0)|((x>>8)&0x0f);
					unsigned char set = tonetarget[x] + FIRST_TONE_COLOR;
					colortab[set] = colorchan[idx];
				}
			}

			// noise channel - similar but different
			{
				// noise is in msb here
				unsigned int x = GPUHitNote[3]>>8;

				if ((GPUHitVol[3]&0x0f) < 0x0f) {
					unsigned char set = (x&0x7)+FIRST_DRUM_COLOR;
					colortab[set] = colorchan[3];
				}
			}
		}

		// and animate the sprites
		// (walk with one pointer per array - indexing makes gcc keep six)
		{
			struct SPRITE *spr = spritelist;
			struct SPRPATH *path = sprpath;
			for (; spr < &spritelist[MAX_SPRITES]; ++spr, ++path) {
				unsigned int skip = 0;

				if (path->delay) {
					--path->delay;
					if (0 == path->delay) {
						// just make it active, it's going to get recalculated below
						spr->y=0;
						skip = 0xffff;
					}
				}
				if (spr->y == SPRITE_OFF) continue;

				if (!skip) {
					path->z += path->zstep;
					path->zstep += ARC_GRAVITY;

					// end when it hits bottom of arc
					if (path->z >= 0) {
						spr->y = SPRITE_OFF;
						continue;
					}

					path->x += path->xstep;
					path->y += path->ystep;
					// no need to check, since we use the arc to end it
				}

				spr->y=(path->y>>4)+(path->z>>6);	// z is in 1/64 pixels
				spr->x=(path->x>>4);
			}
		}

		// build the sprite table for each character row
		{
			unsigned int **tn = tabnext;
			for (int t=0; t<NUMTABLES; ++t) {
				*tn++ = SPRTABLE(t)+2;		// empty: next free is entry 0
			}

			unsigned int *spr = (unsigned int*)spritelist;
			for (; spr < (unsigned int*)&spritelist[MAX_SPRITES]; spr += 2) {
				// y is the MSB of the first word. Rows 0-7 are table 0, and the
				// sprite also covers the next table. Off screen (SPRITE_OFF,
				// >D0) and above the top (negative) come out as 24 or more and
				// are skipped
				unsigned int t = spr[0] >> 11;
				if (t >= NUMTABLES) continue;

				unsigned int *p = tabnext[t];
				if ((unsigned int)p & 0x7f) {	// not full
					p[-2] = spr[0];
					p[-1] = spr[1];
					tabnext[t] = p+2;
				}
				if (t < NUMTABLES-1) {
					p = tabnext[t+1];
					if ((unsigned int)p & 0x7f) {
						p[-2] = spr[0];
						p[-1] = spr[1];
						tabnext[t+1] = p+2;
					}
				}
			}

			// end each table that isn't full
			tn = tabnext;
			for (int t=0; t<NUMTABLES; ++t) {
				unsigned int *p = *tn++;
				if ((unsigned int)p & 0x7f) {
					*((unsigned char*)p - 4) = 0xd0;
				}
			}
		}

		// switch tables as the screen is drawn: a line before each character
		// row starts (255 is the line before 0), point register 5 at its
		// table. After the last one (line 183) go back to wait for vblank.
		{
			unsigned char line = 255;
			unsigned char reg = SPRTABLES >> 7;
			for (int t=0; t<NUMTABLES; ++t) {
				while (SCANLINE != line) { }
				VDP_SET_REGISTER(VDP_REG_SAL, reg);
				line += 8;
				++reg;
			}
		}
	}

}
