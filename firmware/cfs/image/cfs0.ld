/* The CFS image: the vectors and the header where Creality's image has them, then our code and constants, then the start
 * values. ram.ld, made by ram_layout.py, puts the application's data at the addresses it has in Creality's image. GPLv3. */
MEMORY
{
    FLASH : ORIGIN = 0x08003000, LENGTH = 175672 /* Creality's image, the longest the loader is known to have taken */
    RAM : ORIGIN = 0x20000000, LENGTH = 64K
}

ENTRY(Reset_Handler)
malloc = rt_malloc;
calloc = rt_calloc;
free = rt_free;

SECTIONS
{
    .text :
    {
        KEEP(*(.vectors))
        . = ORIGIN(FLASH) + 0x200;
        KEEP(*(.app_header))
        *(.text .text.*)
        *(.rodata .rodata.*)
        . = ALIGN(4);
        __rt_init_start = .; KEEP(*(SORT(.rti_fn*))) __rt_init_end = .;
        __fsymtab_start = .; KEEP(*(FSymTab)) __fsymtab_end = .;
        . = ALIGN(4);
    } > FLASH

    INCLUDE ram.ld
    app_data_load = LOADADDR(.appdata);

    .data : ALIGN(4)
    {
        data_start = .; *(.data .data.*) . = ALIGN(4); data_end = .;
    } > RAM AT > FLASH
    data_load = LOADADDR(.data);

    .bss (NOLOAD) : ALIGN(8)
    {
        bss_start = .; *(.bss .bss.* COMMON) . = ALIGN(8); bss_end = .;
    } > RAM
    .stack (NOLOAD) : { . += 0x400; stack_top = .; heap_start = .; } > RAM

    /DISCARD/ : { *(.ARM.exidx* .ARM.attributes .comment .note*) }
}
ASSERT(app_header == ORIGIN(FLASH) + 0x200, "the header is not at 0x200")
