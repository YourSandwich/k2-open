/* CFS Pro main board: the program behind the boot loader, 0x08004000 on, and the 48 KB of RAM. The order of the input
 * files (sources.txt) and of the sections in them is stock's order; text.ld, rodata.ld and bss.ld are written by
 * build.sh, one line for each object, with the exceptions of link_order.txt. GPLv3. */
ENTRY(Reset_Handler)
EXTERN(malloc)  /* called by a function that stock's link dropped: the C runtime's files come in this order */

MEMORY
{
    FLASH (rx) : ORIGIN = 0x08004000, LENGTH = 240K
    RAM (rwx) : ORIGIN = 0x20000000, LENGTH = 48K
}

SECTIONS
{
    .isr_vector :
    {
        KEEP(*(.isr_vector))
        . = 0x200;
        KEEP(*(.app_header))
    } > FLASH

    .text :
    {
        *(.text)
        INCLUDE text.ld
        *(.text*)
        *(.eh_frame)
        KEEP(*(.init))
        KEEP(*(.fini))
        . = ALIGN(4);
    } > FLASH

    .rodata :
    {
        *(.rodata)
        INCLUDE rodata.ld
        *(.rodata*)
        . = ALIGN(4);
    } > FLASH

    .console_commands :
    {
        console_commands_start = .;
        KEEP(*(.console_commands))
        console_commands_stop = .;
    } > FLASH

    .preinit_array :
    {
        __preinit_array_start = .;
        KEEP(*(.preinit_array*))
        __preinit_array_end = .;
    } > FLASH
    .init_array :
    {
        __init_array_start = .;
        KEEP(*(.init_array*))
        __init_array_end = .;
    } > FLASH
    .fini_array :
    {
        __fini_array_start = .;
        KEEP(*(.fini_array*))
        __fini_array_end = .;
    } > FLASH

    _sidata = LOADADDR(.data);
    .data :
    {
        _sdata = .;
        *(.data)
        *(.data*)
        . = ALIGN(4);
        _edata = .;
    } > RAM AT > FLASH

    .bss :
    {
        _sbss = .;
        *(.bss)
        INCLUDE bss.ld
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } > RAM

    .stack (NOLOAD) :
    {
        . = ALIGN(8);
        end = .;
        . += 0x1400;    /* the C runtime's heap and, above it, the stack */
        _estack = .;
    } > RAM

    /DISCARD/ :
    {
        *(.ARM.exidx*)
        *(.ARM.extab*)
    }
}
