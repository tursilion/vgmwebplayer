// shared by the player (tracker.c) and its startup code (trackinit.c)
#ifndef TRACKER_H
#define TRACKER_H

#define ROWFRAMES   6               // frames per row, 10 rows per second
#define ROWS        14              // rows displayed (leaves a blank line above the text)
#define PLAYHEAD    7               // displayed row that is being heard
#define FIRST_ROW   5               // screen row of the first one
#define ROWSTEP     3               // rows drawn per frame, all but one must fit in ROWFRAMES-1

// the two screen image tables
#define SCREEN1     0x0000
#define SCREEN2     0x0400

// A row is shown at the bottom on the frame after its last one is captured,
// and has ROWS-1-PLAYHEAD more scrolls to go to the playhead
#define DELAYTIME   (ROWFRAMES*(ROWS-PLAYHEAD))

// Characters: 0-31 are the scopes (one color set each), 32-127 the text font
#define CH_NOTE     128             // 24: notes, order matches gentrackdata.py
#define CH_HEX      152             // 16: hex digits
#define CH_BLANK    168             // 8: blank and dim characters
#define CH_BAR      169
#define CH_DASH     170
#define HILITE      48              // offset to the same characters in playhead colors
#define CH_HEAD     224             // 16: header

// columns: 0 blank, 1-2 row number, then for each channel a bar and 6 characters
#define CHANCOL(c)  (4+(c)*7)

#define NONE        0xff

// ring buffer for the delayed audio. Tones still have the command nibble
// if they were triggered on that frame, the noise is in the MSB of tone[3]
struct FRAME {
	unsigned int tone[4];
	unsigned char vol[4];
};
extern struct FRAME delaybuf[DELAYTIME];

// ring buffer of screen rows
extern unsigned char rows[ROWS][32];

// row capture for each channel
struct CAPTURE {
	unsigned int lastnote;
	unsigned int lastvol;       // attenuation last frame
	unsigned int note;          // first note in this row, or NONE
	unsigned int notevol;       // attenuation at that note
	unsigned int shownvol;      // attenuation last displayed
};

// the busiest data is in scratchpad, >8320->836F (free with interrupts off)
#define capture     ((struct CAPTURE*)0x8320)       // 4 channels, 40 bytes
#define phase       ((unsigned int*)0x8348)         // 4 scope positions, 12.4 pixels
#define hilite      ((unsigned int*)0x8350)         // 32 bytes, the playhead row

// set up the screen and the buffers. INITONLY - call it once, before StartSong
void trackerinit(void);

#endif
