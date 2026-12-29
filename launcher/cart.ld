/*
 Launcher cartridge layout

 >6000->7FFF  8K ROM: header, code, constants, initial values of the variables
 >2100->3FFF  variables, then the stack growing down from >4000
*/

OUTPUT_FORMAT("elf32-tms9900", "elf32-tms9900", "elf32-tms9900")
OUTPUT_ARCH(tms9900)
ENTRY(cart_entry)

MEMORY
{
    ROM(rx)     : ORIGIN = 0x6000, LENGTH = 0x2000
    LOWRAM(rw)  : ORIGIN = 0x2100, LENGTH = 0x1F00
}

SECTIONS
{
    .text :
    {
        *crt0_cart.o(.text)
        *(.text .text.* .rodata .rodata.*)
        . = ALIGN(2);
    } > ROM

    /* copied from ROM by crt0_cart */
    .data :
    {
        __data_start = .;
        *(.persist)
        *(.data .data.*)
        . = ALIGN(2);
        __data_end = .;
    } > LOWRAM AT > ROM
    __data_load = LOADADDR(.data);
    __data_size = __data_end - __data_start;

    .bss :
    {
        __bss_start = .;
        *(.bss .bss.* COMMON)
        . = ALIGN(2);
        __bss_end = .;
    } > LOWRAM
    __bss_size = __bss_end - __bss_start;

    ASSERT(cart_header == 0x6000, "cartridge header must be at >6000 - crt0_cart.o has to be linked first")

    /DISCARD/ : { *(.comment) }
}
