* Fake oscilloscope drawing for the tracker visualizer
*
* Each scope is a tile of 2x4 characters, 16x32 pixels, stored as two
* columns of 32 bytes. The name table repeats the tile across the scope.
* The runs of equal bytes are drawn by jumping into an unrolled list of
* moves, so a byte costs one instruction.
* gcc passes arguments in r1-r4, and r0-r8 and r12 are free to use.

	pseg
	even

* void scopewave(int vaddr, unsigned int mask, unsigned int edge, int amp)
* Square wave: mask has a 1 for each column where the wave is high, edge
* a 1 for each column with a vertical line. amp is 0-14 lines from the center.
	def scopewave
scopewave
	mov  r11,r8
	swpb r1
	movb r1,@>8C02          * VDP address low byte
	swpb r1
	ori  r1,>4000           * write mode
	movb r1,@>8C02          * VDP address high byte
	li   r1,>8C00           * VDP write data port

	li   r6,fillend-30      * entry for 15-amp blank lines
	a    r4,r6
	a    r4,r6
	li   r7,fillend         * entry for amp*2 edge lines
	sla  r4,2
	s    r4,r7
	li   r4,2               * two columns
sw1
	clr  r0
	bl   *r6                * blank above
	movb r2,*r1             * high part of the wave
	mov  r3,r0
	bl   *r7                * edges
	mov  r2,r0
	inv  r0
	movb r0,*r1             * low part of the wave
	clr  r0
	bl   *r6                * blank below
	swpb r2                 * second column is in the low bytes
	swpb r3
	dec  r4
	jne  sw1
	b    *r8

* void scopenoise(int vaddr, const unsigned char *bits, int amp)
* Static, amp*2+2 lines high. Uses up to 60 bytes from bits.
	def scopenoise
scopenoise
	mov  r11,r8
	swpb r1
	movb r1,@>8C02
	swpb r1
	ori  r1,>4000
	movb r1,@>8C02
	li   r1,>8C00

	li   r6,fillend-30      * entry for 15-amp blank lines
	a    r3,r6
	a    r3,r6
	li   r7,copyend-4       * entry for amp*2+2 copied lines
	sla  r3,2
	s    r3,r7
	li   r4,2
	clr  r0
sn1
	bl   *r6
	bl   *r7
	bl   *r6
	dec  r4
	jne  sn1
	b    *r8

* write r0 to the VDP. Enter at fillend-2n for n bytes (up to 28)
	.rept 28
	movb r0,*r1
	.endr
fillend
	b    *r11

* copy from r2 to the VDP. Enter at copyend-2n for n bytes (up to 30)
	.rept 30
	movb *r2+,*r1
	.endr
copyend
	b    *r11
