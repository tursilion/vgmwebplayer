// Shared definitions for the VGM web player visualizers
// Each visualizer is an EA#5 program running from >2100->3FFF.
#ifndef VGMWEB_H
#define VGMWEB_H

#include "vdp.h"

// The song (SBF) is loaded separately at >A000, up to the text block
#define SONG_ADDR       ((const unsigned char*)0xA000)
#define SONG_MAXSIZE    (0xFF80-0xA000)

// Text block at the top of RAM: up to 4 lines of 32 characters.
// Lines are fixed width with no terminator; NUL or non-printable
// characters display as spaces.
#define TEXT_ADDR       ((const unsigned char*)0xFF80)
#define TEXT_LINES      4
#define TEXT_WIDTH      32
#define TEXT_LINE(n)    (TEXT_ADDR + (n)*TEXT_WIDTH)

// Put large constant data that is only used during startup in the
// INITONLY section. It loads into the stack area and is overwritten
// once the stack grows - never touch it after init!
#define INITONLY __attribute__((section(".initonly")))

// Wait for the vertical blank via the CRU and clear it by reading status.
// Interrupts are off, so this is the only frame timing we get.
// The VDP status byte is returned for those who care.
#define WAIT_VBLANK(st) { VDP_WAIT_VBLANK_CRU; (st) = VDPST(); }

// Fast CPU to VDP copy (vdpfast.asm) - use for per-frame updates
void vdpcpyfast(int pAddr, const unsigned char *pSrc, int cnt);

// true if a VDP interrupt is pending (without clearing it)
unsigned int vblank_pending(void);

// Write text line 'line' (0-3) to screen row 'row' at full width.
// Uses gImage, so works in graphics or bitmap-text layouts.
void show_text_line(unsigned int line, unsigned int row);

// balls and f18aballs only (balltext.asm): show text lines 0-1 on rows 22-23
// using only the characters the graphics leave free. Startup-only code:
// call it during init, after set_graphics_raw and clearing the screen.
void show_ball_text(void);

// Scan keyboard column 0 (=, space, enter, fctn, shift, ctrl) through the
// CRU - about 100 cycles, versus ~10k for kscanfast(). QUIT (FCTN-=)
// resets the console. Returns true when space is pressed, once space has
// been seen released (so a key held over from the last player is ignored).
unsigned int check_keys(void);

// Chain to the next program (and song) with the scratchpad EA5 loader.
// Mutes the sound and blanks the display first. Does not return - if the
// first file can not be loaded, the player restarts from the top.
void next_song(void) __attribute__((noreturn));

// Mute all four sound channels
void mute_sound(void);

#endif
