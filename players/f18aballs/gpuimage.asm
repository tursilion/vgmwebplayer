# The GPU program image (text, rodata, data) built from f18amain.c, as one
# block for main.c to copy to VDP >1C00. f18amain.bin comes from the build
# folder (the Makefile passes it with -I).

 def f18aprog
 def f18aprog_end

 even
f18aprog:
 .incbin "f18amain.bin"
f18aprog_end:
 even
