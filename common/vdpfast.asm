* Fast CPU to VDP copy for per-frame updates
* void vdpcpyfast(int pAddr, const unsigned char *pSrc, int cnt)
* gcc passes pAddr in r1, pSrc in r2, cnt in r3. Uses r0-r3.
* Unrolled 8x with the VDP data port in a register - about a quarter
* of the cost of the libti99 vdpmemcpy when running from expansion RAM.

	pseg
	def vdpcpyfast
	even

vdpcpyfast
	swpb r1
	movb r1,@>8C02          * VDP address low byte
	swpb r1
	ori  r1,>4000           * write mode
	movb r1,@>8C02          * VDP address high byte
	li   r1,>8C00           * VDP write data port

	mov  r3,r0
	andi r0,7               * odd bytes first
	jeq  vcf2
vcf1
	movb *r2+,*r1
	dec  r0
	jne  vcf1

vcf2
	srl  r3,3               * then blocks of 8
	jeq  vcf4
vcf3
	movb *r2+,*r1
	movb *r2+,*r1
	movb *r2+,*r1
	movb *r2+,*r1
	movb *r2+,*r1
	movb *r2+,*r1
	movb *r2+,*r1
	movb *r2+,*r1
	dec  r3
	jne  vcf3
vcf4
	b    *r11
