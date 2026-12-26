// Fourth musical animation - Tursi 2020
// Wow... took me 3 years to get back to this...

// uses libti99 and libtivgm2
#include "vdp.h"
#include "sound.h"
#include "system.h"
#include "TISNPlay.h"
#include "vgmweb.h"
#include "ani1.c"

#define FIRST_TONE_CHAR 2
#define FIRST_DRUM_CHAR 178
#define FIRST_TONE_COLOR 0
#define FIRST_DRUM_COLOR 22

#define SPRITE_OFF 193

// MUST be power of 2
#define MAX_SPRITES 32
struct SPRITE {
	// hardware struct - order matters
	unsigned char y,x;
	unsigned char ch,col;
};
// the sprite table lives in scratchpad (>8320->839F) - no wait states for
// the per-frame animation and VDP copy. Interrupts are off and the music
// player only uses the >8300 workspace, so this range is free.
#define spritelist ((struct SPRITE*)0x8320)

struct SPRPATH {
	unsigned int delay;
	int xstep,ystep,zstep;
	unsigned int x,y;
	int z;
} sprpath[MAX_SPRITES];
//int start_zstep;

// buffer for working with color table in CPU RAM
unsigned char colortab[32];

// ring buffer for delaying audio - multiple of 15 steps
// sadly, yes, 15 and not 16, which we could mask
#define DELAYTIME 30
unsigned char delayvol[4][DELAYTIME];
unsigned int delaytone[4][DELAYTIME];
int delaypos, finalcount;
unsigned char status;
unsigned char nOldVol[4];
unsigned int nOldVoice[4];

int main() {
	int nextSprite = 0;

	// init the screen
	{
		int x = set_graphics_raw(VDP_SPR_8x8);	// set graphics mode with 8x8 sprites
		vdpmemset(gColor, 0x10, 32);			// all colors to black on transparent
		vdpmemset(gPattern, 0, 8);				// char 0 is blank
		vdpmemset(gImage, 0, 768);				// clear screen to char 0
		vdpchar(gSprite, 0xd0);					// all sprites disabled
		VDP_SET_REGISTER(VDP_REG_COL, COLOR_MAGENTA);	// background color

        // before we go too far, patch the music library NOT to play audio
        // by writing to ROM instead. There's just one place to change, and
        // we'll search for it rather than assuming. This is more reliable
        // than a binary patch but it DOES mean we can't run this from ROM.
        {
            unsigned int *pSrch = (unsigned int*)SongLoop;
            unsigned int x = 50;   // somewhere in the first 50 words
            while (x--) {
                if ((pSrch[0] == 0x0208) && ((pSrch[1] == 0x8400) || (pSrch[1] == 0))) {
                    // here it is: li r8,>8400 (or already patched, if we restarted)
                    pSrch[1] = 0;
                    break;
                }
                ++pSrch;
            }
            // imperfect test, but there's no reason to expect this to change...
            if (pSrch[0] != 0x0208) {
                // do we even have a character set? ;)
                vdpmemcpy(0,"bad lib", 7);
                VDP_SET_REGISTER(VDP_REG_MODE1, x);		// enable the display
                halt();
            }
        }

        // preload the buffer with mutes
        for (int idx=0; idx<4; ++idx) {
            for (int i2=0; i2<DELAYTIME; ++i2) {
                delayvol[idx][i2] = 0x0f | (0x90+(idx*0x20));
                delaytone[idx][i2] = idx*0x2000+0x8001;
            }
        }

		// set up the characters. each of the first 30 color sets
		// are one target (to make lighting them easy)
		// Each graphic is 6 chars, so we will skip the first 2
		// for now (to let char 0 be blank)
		// that leaves the last 16 chars plus 2 per target for text.
		// show_ball_text() (balltext.asm) defines just the characters
		// the text needs in those, from the top down, and we
		// live with the occasional color flash...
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

		// text on the bottom two rows
		show_ball_text();

		VDP_SET_REGISTER(VDP_REG_MODE1, x);		// enable the display
		VDP_REG1_KSCAN_MIRROR = x;				// must have a copy of VDP Reg 1 if you ever use KSCAN
	}

    // get the init color table into CPU memory
    vdpmemread(gColor, colortab, 32);

    // calculate curve (fixed point by scale)
	//start_zstep = 7*(DELAYTIME/15);

	// post-song delay to let the delayed audio finish before restarting
	finalcount = 0;

	for (int idx=0; idx<4; idx++) {
		nOldVol[idx]=0xff;
		nOldVoice[idx]=0;
		for (int i2=0; i2<DELAYTIME; i2++) {
			// mute the history 
			delayvol[idx][i2]=(idx*0x20) + 0x9f;
		}
	}

	for (int idx=0; idx<MAX_SPRITES; idx++) {
		spritelist[idx].y=SPRITE_OFF;
		spritelist[idx].ch=1;
	}

	StartSong(SONG_ADDR,0);
	delaypos = 0;

	for (;;) {
		WAIT_VBLANK(status);		// waits for int and clears it
		if (check_keys()) next_song();
		vdpcpyfast(gSprite, (unsigned char*)spritelist, MAX_SPRITES*4);

		// now that the screen is set, NOW we can play
		CALL_PLAYER_SN;

		if (!(songActive&SONGACTIVEACTIVE)) {
            // chain to the next song once the delayed audio has played out
            if (++finalcount >= DELAYTIME+60) {
                next_song();
            }
        }

		// implement frame
		for (int idx=0; idx<4; idx++) {
            // volume is exactly the same as the old player
			delayvol[idx][delaypos] = songVol[idx];
            // tone data is no longer byte swapped
			unsigned int x = songNote[idx];
			delaytone[idx][delaypos] = x;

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
							// based on math, a divider of 8 should give a max count of 15. Yay!
							d >>= 2;	// 3 for DELAYTIME=15
							if (d > DELAYTIME) d=DELAYTIME;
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
							//pp->zstep = -start_zstep;	// (z is integer)
							pp->zstep = -(d/2);	// half time up, half time down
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
		// next position
		++delaypos;
		if (delaypos>=DELAYTIME) delaypos=0;

		// fade out any colors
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
				unsigned int x = delaytone[idx][delaypos];
                __asm__(
                    "movb %0,@>8400\n\t"    
                    "swpb %0\n\t"
                    "movb %0,@>8400\n\t"
                    "swpb %0"
                    :
                    : "r"(x)
                );
				// and volume just is
				SOUND(delayvol[idx][delaypos]);

				if ((delayvol[idx][delaypos]&0x0f) < 0x0f) {
					// de-swizzle the note
					x=((x<<4)&0x03f0)|((x>>8)&0x0f);
					unsigned char set = tonetarget[x] + FIRST_TONE_COLOR;
					colortab[set] = colorchan[idx];
				}
			}

			// noise channel - similar but different
			{
				// noise is in msb here
				unsigned int x = delaytone[3][delaypos]>>8;
				SOUND(x);
				// and volume just is
				SOUND(delayvol[3][delaypos]);

				if ((delayvol[3][delaypos]&0x0f) < 0x0f) {
					unsigned char set = (x&0x7)+FIRST_DRUM_COLOR;
					colortab[set] = colorchan[3];
				}
			}

			// write it back
			vdpcpyfast(gColor, colortab, 32);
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
					++path->zstep;

					// end when it hits bottom of arc
					if (path->z >= 0) {
						spr->y = SPRITE_OFF;
						continue;
					}

					path->x += path->xstep;
					path->y += path->ystep;
					// no need to check, since we use the arc to end it
				}

				spr->y=(path->y>>4)+(path->z);
				spr->x=(path->x>>4);
			}
		}
	}

}
