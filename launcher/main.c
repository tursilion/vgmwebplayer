// Music box launcher - starts the chain at PI.HTTP://harmlesslion.com/musicbox/RND1
#include "vgmweb.h"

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
	next_song();
}
