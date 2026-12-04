// Music box launcher - starts the chain at PI.https://harmlesslion.com/musicbox/RND1
// If an F18A is detected, it asks for FND1 instead. The server patches the
// name into every visualizer it sends, so the whole run keeps the F.
#include "vdp.h"
#include "f18a.h"
#include "vgmweb.h"

extern void vgm_init(void);
extern unsigned char FILENAME[];		// chain loader file name, length byte before it

// next_song() restarts the program if the first file can't be loaded. That
// replays the song in a player, but here it would retry forever, so the
// second try resets the console instead. The flag is kept in the loaded
// image (.persist, linked into .text), which the restart doesn't clear like bss.
__attribute__((section(".persist"))) unsigned int tried = 0;

int main() {
	if (tried) {
		__asm__ volatile ("blwp @>0000");
	}
	tried = 1;

	// the test program goes in VRAM at >3F00, inside the disk buffers, so
	// redo CALL FILES(1) afterwards. Not an F18A: R1 is corrupted, which
	// next_song() sets anyway.
	if (detect_f18a()) {
		lock_f18a();
		FILENAME[FILENAME[-1]-4] = 'F';		// RND1 -> FND1
	}
	vgm_init();

	next_song();
}
