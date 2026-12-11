# crt0 for the F18A GPU side of f18aballs (copy of common/crt0_ea5.asm)
#
# The CPU copies the image (text, rodata and data as one block) to VDP >1C00
# and starts the GPU there, so _start must be first. Initialized data is
# already in place after that copy, only bss needs clearing.
# No LWPI, LIMI, scratchpad or console setup - none of that exists on the GPU.
# GPU dedicated RAM runs from >4000 to >47FF

 def _start

_start:
# Initialize BSS segment to zeroes
  li   r1, __bss_start
  li   r2, __bss_end
  s    r1, r2          # R2 = Size of BSS section
  jeq  bss_clear_end
bss_clear_top:
  clr  *r1+
  dect r2
  jgt  bss_clear_top
bss_clear_end:

# Stack grows down from >4800
  li sp, >4800

  bl @main

# stop the GPU if main ever returns
  idle
