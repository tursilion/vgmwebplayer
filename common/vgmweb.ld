/*
 VGM web player - EA#5 visualizer layout

 >2000->20FF  reserved (OS / loader)
 >2100->3FFF  player: code, rodata, data, bss, then stack growing down from >4000
 >A000->FF7F  song data (SBF, up to 24k less the text block)
 >FF80->FFFF  text block: 4 lines x 32 characters
*/

OUTPUT_FORMAT("elf32-tms9900", "elf32-tms9900", "elf32-tms9900")
OUTPUT_ARCH(tms9900)
ENTRY(_start)

/* minimum stack we insist on keeping free above the program */
__stack_reserve = 0x200;
/* stack needed during init, above any INITONLY data (chuck measured 60 bytes in the simulator, and has 72 above its INITONLY data) */
__init_stack = 0x48;

MEMORY
{
    LOWRAM(xrw) : ORIGIN = 0x2100, LENGTH = 0x1F00
}

SECTIONS
{
    .text :
    {
        *crt0_ea5.o(.text)
        *(.text .text.* .rodata .rodata.*)
        /* writable data that a restart from _start must not clear */
        *(.persist)
    } > LOWRAM

    .data :
    {
        *(.data .data.*)
    } > LOWRAM

    .bss :
    {
        *(.bss .bss.* COMMON)
        . = ALIGN(2);
    } > LOWRAM

    /* music player work area - initialized by StartSong */
    .songdat :
    {
        *(songDatVars)
        . = ALIGN(2);
    } > LOWRAM

    __prog_end = .;

    /* Data only needed during startup (e.g. graphics copied to VRAM). It is
       loaded above the program, in the stack area, and the stack is free to
       grow over it once init is done. Mark data with INITONLY (vgmweb.h). */
    .initonly :
    {
        *(.initonly)
        . = ALIGN(2);
    } > LOWRAM

    __load_end = .;

    ASSERT(__prog_end <= 0x4000 - __stack_reserve, "player too large: less than __stack_reserve bytes left for the stack")
    ASSERT(__load_end <= 0x4000 - __init_stack, "initonly data too large: not enough stack left above it during init")

    /DISCARD/ : { *(.comment) }
}
