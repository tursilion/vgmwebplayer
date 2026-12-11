// f18aballs: two custom copies of the libtivgm2 SN player (from TISNPlay.h)
//   real* - realPlayerTIHandEdit.asm, realPlayerTIHandlers.asm
//   mute* - mutePlayerTIHandEdit.asm, mutePlayerTIHandlers.asm
// Both share the decoder in CPlayerCommonHandEdit.asm. The names are all
// custom so they can't be mixed up with the stock library (not linked here).
// Only the 60Hz loop is built.
#ifndef INCLUDE_CUSTOMPLAYERS_H
#define INCLUDE_CUSTOMPLAYERS_H

#ifndef true
#define true 1
#endif
#ifndef false
#define false 0
#endif

#ifndef DEFINED_TI_TYPES
#define DEFINED_TI_TYPES
typedef int int16;              // must be 16 bit or larger, signed is okay
typedef unsigned int uint16;    // must be 16 bit or larger, unsigned
typedef unsigned char uint8;    // must be 8 bit unsigned
typedef unsigned char uWordSize;// most efficient word size, 8 bits or more unsigned
#endif

// we define bits for songActive per LSB 8-bits
#define SONGACTIVEACTIVE 0x01   // song is playing
#define SONGACTIVEHALF   0x02   // flag to track which half is being processed
#define SONGACTIVEMUTE1  0x80   // mute channel 1 (more of a disable, mute isn't forced)
#define SONGACTIVEMUTE2  0x40   // mute channel 2
#define SONGACTIVEMUTE3  0x20   // mute channel 3
#define SONGACTIVEMUTE4  0x10   // mute noise

// ---- real: the stock player, renamed
void realStartSong(const unsigned char *pSbf, uWordSize songNum);
void realStopSong();
void realSongLoop();            // use CALL_PLAYER_REAL
extern volatile uint8 realSongVol[4];
extern volatile uint16 realSongNote[4];
#define realSongActive (realSongNote[3]&0xff)
#define isRealPlaying ((realSongNote[3]&SONGACTIVEACTIVE) != 0)

#define CALL_PLAYER_REAL \
    __asm__ volatile (                                              \
        "bl @realSongLoop"                                          \
        : /* no outputs */                                          \
        : /* no arguments */                                        \
        : "r0","r1","r2","r3","r4","r5","r6","r7","r8","r9","r11","r12","r13","r14","r15","cc"   \
        )

// ---- mute: the player that feeds the GPU
void muteStartSong(const unsigned char *pSbf, uWordSize songNum);
void muteStopSong();
void muteSongLoop();            // use CALL_PLAYER_MUTE
extern volatile uint8 muteSongVol[4];
extern volatile uint16 muteSongNote[4];
#define muteSongActive (muteSongNote[3]&0xff)
#define isMutePlaying ((muteSongNote[3]&SONGACTIVEACTIVE) != 0)

#define CALL_PLAYER_MUTE \
    __asm__ volatile (                                              \
        "bl @muteSongLoop"                                          \
        : /* no outputs */                                          \
        : /* no arguments */                                        \
        : "r0","r1","r2","r3","r4","r5","r6","r7","r8","r9","r11","r12","r13","r14","r15","cc"   \
        )

#endif  // file include
