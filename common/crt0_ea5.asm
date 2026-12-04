# crt0 for the VGM web player visualizers
#
# Each player is an EA#5 program that loads and runs entirely in low
# expansion RAM (>2100->3FFF, the first 256 bytes are left to the OS).
# High RAM is left alone for the song (>A000) and the text block (>FF80).
#
# This must be the first object linked so that _start is the load address.

 def _start
 def _init_data
 def sv8370

_start:
# Disable interrupts - the players poll the VDP via CRU
  limi 0

# C workspace (the music player also assumes >8300)
  lwpi >8300

# Initialize data segment (normally loaded in place by the EA5 loader,
# in which case elf2ea5 leaves the size at 0)
  li   r0, _init_data
  mov  *r0+, r1        # R1 = Start of data section
  mov  *r0+, r2        # R2 = Location of initial data
  mov  *r0+, r3        # R3 = Size of data section
  jeq  data_copy_end
data_copy_top:
  mov  *r2+, *r1+
  dect r3
  jgt  data_copy_top
data_copy_end:

# Initialize BSS segment to zeroes
  mov  *r0+, r1        # R1 = Start of BSS section
  mov  *r0, r2         # R2 = Size of BSS section
  jeq  bss_clear_end
bss_clear_top:
  clr  *r1+
  dect r2
  jgt  bss_clear_top
bss_clear_end:

# Clear flags and user interrupt hook
  li r1,>0100
  mov r1,@>83fc
  clr @>83c4

# Stack at the top of low RAM, grows down toward the program
  li sp, >4000

# set up the libti99 VDP variables
  bl @vdpinit

# CALL FILES(1) - moves the disk buffers above the bitmap mode tables
  bl @vgm_init

# keep the top-of-VDP pointer for the chain loader (balls reuses scratchpad)
  mov @>8370,@sv8370

  bl @main

# reset the console on return
  blwp @>0000

# >8370 at startup, restored by next_song()
sv8370:
  data >37D7

# Data initialization structure, filled in by elf2ea5
_init_data:
  data 0   # Start of data section
  data 0   # Location of initial contents of data section
  data 0   # Size of data section
  data 0   # Start of BSS section
  data 0   # Size of BSS section
