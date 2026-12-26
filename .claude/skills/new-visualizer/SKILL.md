---
name: new-visualizer
description: Create, port or tune a music visualizer for the VGM web player (TI-99/4A EA#5 programs in /mnt/d/work/ti/vgmwebplayer). Covers the player skeleton, the memory and frame-time budgets, libtivgm2 song data, text block, chain loading, graphics-mode vs bitmap-mode setup, and the simulator checks (frame cycles, stack depth, screen snapshots). Use when adding a new visualizer, changing an existing one, or when one is too big or too slow.
---

# New VGM web player visualizer

Each visualizer is a standalone EA#5 program in `players/<name>/`. It plays the
song already loaded at >A000, shows up to 4 text lines from >FF80, and chain
loads the next program when the song ends or space is pressed. Read
`README.md` for the memory map and the existing players. Copy from
the closest existing one:

| Player | Mode | Good example of |
|---|---|---|
| `players/piano` | graphics | sprites, simple per-frame drawing |
| `players/balls` | graphics | many sprites, scratchpad data, delayed audio, `-O2` |
| `players/chuck` | bitmap | big init-only graphics, LZ packing, per-character animation |
| `players/blinken` | graphics | polling vblank and doing work between frames |
| `players/fft` | bitmap | colors by screen third, redraw only what changed, rise cap |

## Steps

1. `mkdir players/<name>`. Copy `template/main.c` and `template/Makefile` from
   this skill. Set `NAME` (EA5 base name, max 9 chars, the output is `<NAME>1`).
2. Add the folder name to `PLAYERS` in the top `Makefile`.
3. Write the visualizer (rules below), then `make <name>`. The build prints
   program end, load end and runtime stack. The link fails if less than 0x200
   bytes are left for the stack.
4. Check it in the simulator:
   - `.claude/skills/new-visualizer/scripts/check.sh <name>` reports frame
     cycles (min/avg/max, count over 50K), deepest C stack, startup stack, and
     whether it chained to `EA5LD` at the song end.
   - `test/runsim.sh <name>` prints the text screen (graphics mode only shows
     chars 32-127; bitmap and chars >= 128 show as `.`).
   - `.claude/skills/new-visualizer/scripts/snapshot.sh <name> <frame>` dumps
     VRAM and RAM mid-song. Decode the name table with python to check what is
     on screen, and compare it against the program's state in RAM (addresses
     from `build/<name>/<NAME>.map`).
   - Space: `test/runsim.sh <name> -- --crukey 0 1 3000000 3200000` should
     chain right after 3M instructions.
5. Copy `dist/<NAME>1` to the server's `viz/` folder. RND1 picks from there.

## Rules

**Main loop:** one `WAIT_VBLANK(status); CALL_PLAYER_SN; if (check_keys()) next_song();`
per frame, then the drawing. Interrupts stay off (LIMI 0), and vblank is polled
on the CRU. When `songActive & SONGACTIVEACTIVE` clears, let the animation
settle for about 60 frames, then call `next_song()`. It doesn't return.

**Song data** (libtivgm2, `TISNPlay.h`):
- `songVol[0-3] & 0x0f`: attenuation, 0 loudest, 15 off.
- `songNote[0-2]`: mangled tone. The 10-bit counter is
  `((n&0xff)<<4)|((n&0x0f00)>>8)`, and the frequency is `111860/counter` Hz.
  The top nibble is the trigger (command) nibble when a note was just
  written. Strip it yourself if you need change detection (see chuck).
- `songNote[3]>>8 & 7`: noise (bit 2 white, bits 0-1 shift rate).
  `songNote[3]` LSB is songActive. Don't change it.

**Text:** `show_text_line(line, row)` writes 32 characters from >FF80 through
`gImage`. It needs a font in chars 32-127 for that row: `charsetlc()` in
graphics mode, or in bitmap mode the bottom third (see fft: `TrueLowerCase` at
`gPattern+0x1300`, `gplvdp(0x0018, gPattern+0x1100-1, 64)`, colors at
`gColor+0x1000`). If the visualizer needs nearly every character, define
just the ones the text uses in the free codes (balls, `common/balltext.asm`).
blinken shows no text.

**Memory:** everything is in >2100->3FFF: code, data, bss, then the stack down
from >4000. There's no other RAM (>A000 up is the song and text).
- Big init-only data (graphics copied to VRAM once): mark it `INITONLY`. It
  loads above the program and the stack overwrites it after startup. Startup
  stack use must fit above it in `__init_stack` (0x48 in `common/vgmweb.ld`,
  chuck measured 60 bytes and has only 72 free). `check.sh` reports both numbers.
- Still too big: LZ-pack it at build time with `tools/lzpack.py` and unpack it
  into VRAM with an `unlz()` like chuck's. Back references are read from VRAM,
  so no CPU buffer is needed.
- `bitmapmode()` in chuck/fft avoids libti99 `set_bitmap_raw`, which drags in
  ~600 bytes of console scroll code.
- Every player carries ~1K of shared overhead (chain loader, dsrlnkraw, files,
  vdpinit). Don't add code to `common/vgmweb.c` that only one player
  needs. It's linked into every player, and balls has 556 bytes of stack left.

**VRAM:** the startup code calls FILES(1), so the disk buffers start around >3BE4.
Keep VRAM use below that. Bitmap tables end at >37FF.

**Scratchpad:** >8300-831F is the workspace, and the player uses only that.
>8320->839F is free with interrupts off (balls keeps its sprite table there
for speed, and `next_song()` restores >8370 afterwards). Don't touch >83C0 and
up.

**Frame budget:** ~50,000 cycles per 60Hz frame, including the player's
~5K. Aim for a worst case under ~45K, since the simulator's cycle model is an
estimate. Code and data in expansion RAM pay wait states on every access, so:
- Redraw only what changed, and cap work per frame (fft caps bar rise at 24px
  per frame and fades half the bars per frame).
- Use `vdpcpyfast()` for per-frame VDP copies (libti99's `vdpmemcpy` costs ~4x as much).
- Avoid `kscanfast()` (10K cycles). `check_keys()` already scans space and QUIT.
- Walk arrays with pointers in hot loops (gcc otherwise keeps one pointer
  per field), use tables instead of multiplies, and try `OPT = -O2` in the
  player Makefile.
- Find the cost: `SPANPROF=/tmp/x.txt check.sh <name>` writes `PC cycles` for
  the worst frame. Map PCs to functions with `tms9900-objdump -d build/<name>/<NAME>.elf`.

## Simulator options added for this project
`--spanpc A B`, `--spanlimit N`, `--spanprof F`, `--pcprof F`, `--minword ADDR`,
`--crukey COL ROW FROM TO`. See the ti99-simulator skill. `test/runsim.sh`
chains the player, the song (`test/ab_psg.sbf`) and a sample text block, and
stops at `EA5LD`.
