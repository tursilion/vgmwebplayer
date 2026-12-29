# crt0 for the cartridge build of the launcher (menu title JUKEBOX)
#
# One 8K ROM at >6000, no bank switching. The code runs from ROM, only the
# variables are in low expansion RAM (see cart.ld). Replaces crt0_ea5.asm.
#
# This must be the first object linked so the header is at >6000.

 def cart_header
 def cart_entry
 def _start
 def sv8370

# cartridge header - >6000->6017, the code follows it
cart_header:
  byte >aa,>01         # valid header, version
  data 0
  data 0               # power-up list
  data proglist        # program list
  data 0               # DSR list
  data 0               # subprogram list

proglist:
  data 0               # no more programs
  data cart_entry
  byte 7
  text 'JUKEBOX'
  even

# Entry from the console menu: copy the initialized variables to RAM.
# next_song() restarts at _start instead, so 'tried' and the patched file
# name survive a failed load, as they do in the EA5 version.
cart_entry:
  limi 0
  lwpi >8300
  li   r0, __data_load
  li   r1, __data_start
  li   r2, __data_size
data_copy:
  mov  *r0+, *r1+
  dect r2
  jgt  data_copy

_start:
# Interrupts off, C workspace
  limi 0
  lwpi >8300

# Clear BSS
  li   r1, __bss_start
  li   r2, __bss_size
  jeq  bss_done
bss_clear:
  clr  *r1+
  dect r2
  jgt  bss_clear
bss_done:

# Clear flags and user interrupt hook
  li   r1, >0100
  mov  r1, @>83fc
  clr  @>83c4

# Stack at the top of low RAM
  li   sp, >4000

  bl   @vdpinit
  bl   @vgm_init

# keep the top-of-VDP pointer for the chain loader
  mov  @>8370, @sv8370

  bl   @main

# reset the console on return
  blwp @>0000

  .section .persist
sv8370:
  data >37D7
