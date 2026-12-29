20261225

# VGM web player

EA#5 music visualizers for the TI-99/4A, built on libtivgm2 (vgmcomp2). Each
player runs entirely from low expansion RAM and plays whatever song has been
loaded into high RAM, so any compressed song can be paired with any player.

## Memory map

| Range | Use |
|---|---|
| `>2000->20FF` | reserved (OS / loader) |
| `>2100->3FFF` | player: code, data, bss, then the stack growing down from `>4000` |
| `>8320->839F` | balls only: sprite table (scratchpad, for speed) |
| `>8320->836F` | tracker only: note capture, scope phase, playhead row (scratchpad, for speed) |
| `>A000->FF7F` | song (SBF), up to 24448 bytes |
| `>FF80->FFFF` | text block: 4 lines x 32 characters, fixed width, no terminator |

Text lines are shown as-is; NUL and non-printable bytes display as spaces.

## Players

| Player | Files | Text lines shown | Notes |
|---|---|---|---|
| balls | `BALLS1` | 0-1, rows 22/23 (see below) | Animusic-style. Audio is delayed 30 frames so balls land on the beat |
| f18aballs | `F18_BALLS1` | 0-1, rows 22/23 (see below) | balls with the graphics on the F18A GPU: 256 balls, 90 frame delay |
| piano | `PIANO1` | 0-3, rows 17/19/21/22 | |
| chuck | `CHUCK1` | 0-3, rows 17/19/20/22 | Bitmap mode. Graphics are LZ packed and INITONLY (see below) |
| blinken | `BLINKEN1` | none (ball chars overlap the font) | C port of the 680Rock-based asm |
| fft | `FFT1` | 0-3, rows 20-23 | Fake FFT: 20 equalizer bars by note frequency, bitmap mode for red/yellow/green thirds |
| tracker | `TRACKER1` | 0-3, rows 20-23 | Protracker style: scrolling notes and volumes, fake scopes. Audio is delayed 42 frames so notes scroll up to the playhead |

When the song ends, or space is pressed, the player chains to the next
program with the scratchpad EA5 loader (`common/ea5ld.a99`, from the
Phoenix Wright port). The filename built in is
`PI.https://harmlesslion.com/musicbox/RND1` (RND2, RND3... for the rest of
the chain), so the server decides what plays next. If the first file can't
be loaded, the player restarts and plays its song again.

The launcher (`launcher/`, MUSICBOX1) runs `detect_f18a()` and asks for FND1
instead when an F18A is present. The server patches the name that was asked
for into each visualizer it sends, so the first letter (the video hardware)
stays the same for the whole run. See `$HARDWARE` in `server/index.php`.

`make cart` builds the same launcher as a cartridge, `dist/launcher/JUKEBOX8.bin`
(8K at >6000, not banked, menu title JUKEBOX). The code runs from ROM and
only the variables are in low RAM (`launcher/cart.ld`, `launcher/crt0_cart.asm`),
so it still needs the 32K expansion.

Space only counts after it has been seen released, so a key held over from
the previous player is ignored. FCTN-= (QUIT) resets the console. Both are
read from keyboard column 0 with one CRU scan, about 100 cycles. kscanfast()
cost 10,288 cycles per call plus 280 bytes, too much for balls.

The players poll the VDP through the CRU with interrupts off.

## Building

```
make            # library + all players -> dist/<NAME>1 (TIFILES)
make piano      # one player
make cart       # launcher cartridge -> dist/launcher/JUKEBOX8.bin
make test       # run each in ti99sim with test/ab_psg.sbf, stopping at EA5LD
make clean
```

Toolchain paths are in `common/tools.mk` (override from the environment).

## Layout

- `common/`: crt0, linker script `vgmweb.ld`, shared helpers (`vgmweb.h/.c`),
  fast VDP copy (`vdpfast.asm`), shared rules `player.mk`
- `lib/libtivgm2/`: player library sources (copied from vgmcomp2)
- `players/<name>/`: one folder per visualizer. Its Makefile sets `NAME`,
  `OBJECTS` and optionally `OPT`, then includes `common/player.mk`
- `tools/lzpack.py`: LZ packer for init-time graphics (chuck runs it at build time)
- `players/blinken/original/`, `players/readme_original.txt`: reference
- `test/`: `ab_psg.sbf` and `runsim.sh`
- `build/` and `dist/` are generated

## Notes for new players

- The link fails if less than `__stack_reserve` (0x200) bytes are left for
  the stack. The build prints the program end and the stack size.
- `INITONLY` data (vgmweb.h) is loaded above the program, in the stack area,
  and the stack overwrites it after startup. Use it for large data that is
  only copied to VRAM once.
- The libtivgm2 work area (`songDatVars`) is placed after bss. StartSong
  initializes it.
- The chain loader and libti99 `dsrlnkraw` add about 870 bytes to every
  player. Space is tight in balls (568 bytes of stack, load ends
  >3FB4 against the >3FB8 limit) and chuck (load ends
  >3F54 against the >3F80 limit).
- The balls graphics leave 74 characters free: 240-255, and the first two of
  each color set below that. `show_ball_text()` (`common/balltext.asm`,
  INITONLY) defines only the characters the text needs there, from 255 down.
  Characters below 240 flash with the target that owns their color set.
- Chuck unpacks its graphics in VRAM (scratch at >2CA0), so back
  references need no CPU buffer. To pack other init-time data, see
  `tools/lzpack.py`.
- Tracker draws the next scroll position in a second screen image table
  (>0400), 3 rows per frame, and flips VDP register 2 to scroll. Its startup
  code is INITONLY too (`trackinit.c`). `trackdata.h` comes from
  `gentrackdata.py`.
- The EA5 length word is the data size without the 6-byte header, as in
  TI's 1981 Editor/Assembler. elf2ea5 keeps this for compatibility.
- Frame budget: about 50,000 cycles at 60Hz. Check with the simulator:
  `test/runsim.sh balls -- --spanpc <after-wait> <wait-start>` reports
  min/avg/max cycles per frame, and `--spanprof FILE` dumps a per-PC profile
  of the worst frame.

## Frame timing (ti99sim cycle model, one pass of ab_psg.sbf)

| Player | avg | worst core-loop frame |
|---|---|---|
| balls | 30.0K | 47.2K |
| piano | 22.1K | 35.4K |
| chuck | 5.6K | 37.9K |
| blinken | n/a | music is polled between fade rows. Max poll gap 17K |
| fft | 19.2K | 35.7K |
| tracker | 29.1K | 34.6K |

No frame goes over budget.
