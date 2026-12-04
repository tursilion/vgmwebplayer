// Shared helpers for the VGM web player visualizers
#include "vdp.h"
#include "sound.h"
#include "vgmweb.h"
#include "files.h"

// called by crt0 at startup: CALL FILES(1), so the disk buffers sit above
// >3BE4 instead of >37D8, clear of the bitmap color table (to >37FF)
void vgm_init(void) {
	files(1);
}

unsigned int vblank_pending(void) {
	unsigned int ret;
	__asm__ volatile ("clr r12\n\tclr %0\n\ttb 2\n\tjeq vbp%=\n\tseto %0\nvbp%=:": "=r"(ret) : : "r12","cc");
	return ret;
}

void show_text_line(unsigned int line, unsigned int row) {
	const unsigned char *p = TEXT_LINE(line);
	VDP_SET_ADDRESS_WRITE(gImage + (row<<5));
	for (unsigned int idx=0; idx<TEXT_WIDTH; ++idx) {
		unsigned char c = *(p++);
		if ((c < ' ') || (c > '~')) c = ' ';
		VDPWD(c);
	}
}

// keyboard column 0 bits from check_keys' scan (1 = pressed)
#define KEY_EQUALS  0x0100
#define KEY_SPACE   0x0200
#define KEY_FCTN    0x1000

// set once space has been seen released
static unsigned char spaceArmed;

// scratchpad loader (ea5ld.a99) and the >8370 value saved by crt0
extern void EA5LD(void);
extern unsigned int sv8370;

unsigned int check_keys(void) {
	unsigned int k;
	// select column 0, settle, read 8 rows (0 = pressed), invert
	__asm__ volatile ("li r12,>0024\n\tclr %0\n\tldcr %0,3\n\tsrc r12,7\n\tli r12,>0006\n\tstcr %0,8\n\tinv %0" : "=r"(k) : : "r12","cc");

	if ((k & (KEY_FCTN|KEY_EQUALS)) == (KEY_FCTN|KEY_EQUALS)) {
		mute_sound();
		__asm__ volatile ("blwp @>0000");
	}
	if (k & KEY_SPACE) {
		return spaceArmed;
	}
	spaceArmed = 1;
	return 0;
}

void next_song(void) {
	mute_sound();
	VDP_SET_REGISTER(VDP_REG_MODE1, VDP_MODE1_16K);	// blank the display while loading
	*((volatile unsigned int*)0x8370) = sv8370;		// top of VDP for the DSR, players may reuse scratchpad
	EA5LD();
	// only returns if the first file was not found - start over
	__asm__ volatile ("b @_start");
	for (;;) { }
}

void mute_sound(void) {
	MUTE_SOUND();
}
