/*
 f18aballs - F18A GPU side

 The GPU sees VDP RAM at >0000->3FFF. The CPU copies one block (text,
 rodata, data) from __gpu_image to __gpu_image_end into VDP >1C00 and starts
 the GPU at >1C00. bss follows the data and is cleared by crt0_gpu.

 >0000->0FFF  VDP tables and the CPU/GPU interface at >03A0
 >1000->1BFF  24 sprite tables, one per character row (0x80 each)
 >1C00->      GPU program, data, then bss
 >3BE4->3FFF  disk buffers after CALL FILES(1) - keep clear
 >4000->47FF  GPU RAM: stack top >4800 (grows down)
*/

OUTPUT_FORMAT("elf32-tms9900", "elf32-tms9900", "elf32-tms9900")
OUTPUT_ARCH(tms9900)
ENTRY(_start)

MEMORY
{
    GPURAM(xrw) : ORIGIN = 0x1C00, LENGTH = 0x1FE4
}

SECTIONS
{
    .text :
    {
        __gpu_image = .;
        *crt0_gpu.o(.text)
        *(.text .text.* .rodata .rodata.*)
    } > GPURAM

    .data :
    {
        *(.data .data.*)
        . = ALIGN(2);
        __gpu_image_end = .;
    } > GPURAM

    .bss :
    {
        __bss_start = .;
        *(.bss .bss.* COMMON)
        . = ALIGN(2);
        __bss_end = .;
    } > GPURAM

    __gpu_end = .;

    /DISCARD/ : { *(.comment) }
}
