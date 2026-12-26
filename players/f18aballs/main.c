// 2026 - F18A version of Ball Visualizer
// the CPU side is just a stub with the music player,
// the F18A side will do all the graphics

// uses libti99 and libtivgm2
#include "vdp.h"
#include "f18a.h"
#include "sound.h"
#include "system.h"
#include "customplayers.h"
#include "vgmweb.h"

// this has to match what the F18A is doing for the ending to look right
#define DELAYTIME 90
int delaypos;
int finalcount;
unsigned char status;

// VDP memory map
//  0000-03ff   Screen Image Table
//  0300-037f   Sprite table
//  0380-039f   Color table
//  03a0-07ff   GPU interface
//  0800-0fff   Sprite and Tile pattern tables
//  1000-1bff   24 sprite tables, one per character row (0x80 each)
//  1c00-3be3   GPU program and data (disk buffers from 3be4)
//  4000-47ff   GPU bss and stack

// has to match on both programs
// 8 bytes of songNote, 4 bytes of songVol, 1 byte of shutdown request
#define GPUINTERFACE 0x03a0
// these notes are for the launch
    #define GPUNote     (GPUINTERFACE+0)
    #define GPUVol      (GPUINTERFACE+8)
// these notes are for the strike
    #define GPUHitNote  (GPUINTERFACE+12)
    #define GPUHitVol   (GPUINTERFACE+20)
// set this to make the GPU idle
    #define GPUShutdown (GPUINTERFACE+24)

// the GPU program image (gpuimage.asm)
extern const unsigned char f18aprog[], f18aprog_end[];

int main() {
    {
        // we assume a calling program already made sure we have an F18A
        // otherwise you won't see much ;)
        unlock_f18a();
        
        // we have a custom player now, so we don't need to patch in a fake mute
        
        int x = set_graphics_raw(VDP_SPR_8x8);  // just to get the value for kscan
		VDP_REG1_KSCAN_MIRROR = x;				// must have a copy of VDP Reg 1 if you ever use KSCAN

        // text on the bottom two rows, before the GPU starts so we don't
        // share the VDP. The GPU leaves those rows and characters alone.
        vdpmemset(gImage+(22*32), 0, 64);
        show_ball_text();
    }
    
    // now init the gpu
    // f18aprog is the GPU image (text, rodata and data as one block, built
    // from f18amain.c and linked at >1C00) - see gpuimage.asm
    vdpmemcpy(0x1C00, f18aprog, f18aprog_end - f18aprog);
    startgpu_f18a(0x1C00);
    
    // GPU will be ready almost instantly from our point of view

	// post-song delay to let the delayed audio finish before restarting
	finalcount = 0;
	muteStartSong(SONG_ADDR,0);
	
	// when this hits 0 we can start the real player
	delaypos = DELAYTIME;

	for (;;) {
		WAIT_VBLANK(status);		// waits for int and clears it

		// Copy last frame's notes to the GPU first, so all of our VDP access
		// is done right after vblank starts (line 192). Later in the frame it
		// can collide with the GPU switching register 5 (lines 255-183),
		// which seemed to corrupt the VDP registers on hardware. Both note
		// streams are a frame late, so they stay in step.
        vdpmemcpy(GPUNote, (const unsigned char*)muteSongNote, 8);
        vdpmemcpy(GPUVol, (const unsigned char*)muteSongVol, 4);
        if (delaypos == 0) {
            vdpmemcpy(GPUHitNote, (const unsigned char*)realSongNote, 8);
            vdpmemcpy(GPUHitVol, (const unsigned char*)realSongVol, 4);
        }

		if (check_keys()) {
            vdpchar(GPUShutdown, 0xff);
            // should be very fast, but we'll give it just a moment
            // by doing some unnecessary housekeeping before we reset
            muteStopSong();
            reset_f18a();
            next_song();
        }

		// call the player - the notes are copied over next frame
		CALL_PLAYER_MUTE;

		if (!(muteSongActive&SONGACTIVEACTIVE)) {
            // chain to the next song once the delayed audio has played out
            if (++finalcount >= DELAYTIME+60) {
                vdpchar(GPUShutdown, 0xff);
                // should be very fast, but we'll give it just a moment
                // by doing some unnecessary housekeeping before we reset
                muteStopSong();
                realStopSong();
                reset_f18a();
                next_song();
            }
        }

        // now call the other player for real notes
        if (delaypos) {
            --delaypos;
            if (delaypos == 0) {
                realStartSong(SONG_ADDR, 0);
            }
        } else {
            CALL_PLAYER_REAL;
        }
	}
}
