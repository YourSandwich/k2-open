/* The motor app's placement, from the mot_023 map (notes/boards/mot_023.md, "Chip and core"): code from
 * 0x3000 above the bootloader, the version header at image offset 0x200, .data copied from flash by the start-up,
 * the stack at the top of 20 KiB of RAM. GPLv3. */
ENTRY(_start)

__stack_size = 4096;
PROVIDE(_stack_size = __stack_size);

/* FLASH holds 118784 B from 0x3000, to 0x20000: stock's link region (start-up 0x374c: highcode from 0x20000), so ld
 * refuses a longer image; the device record page is at 0x08022B00 (map, "Flash: what the image writes"). Whether the
 * bootloader bounds the image's length is not known. */
MEMORY
{
    FLASH (rx) : ORIGIN = 0x00003000, LENGTH = 118784
    RAM (xrw) : ORIGIN = 0x20000000, LENGTH = 20K
}

SECTIONS
{
    .init :
    {
        _sinit = .;
        . = ALIGN(4);
        KEEP(*(SORT_NONE(.init)))
        . = ALIGN(4);
        _einit = .;
    } >FLASH AT>FLASH

    .vector :
    {
        *(.vector);
        . = ALIGN(64);
        KEEP(*(.app_header))
    } >FLASH AT>FLASH

    .text :
    {
        . = ALIGN(4);
        *(.text)
        ch32v30x_it.o(.text.*)
        system_ch32v30x.o(.text.*)
        startup.o(.text.*)
        /* The app: each unit at stock's address, zero up to the next (gen_standins.py, app_place.ld). */
        FILL(0x00)
        INCLUDE app_place.ld
        INCLUDE app_sdk.ld
        /* By name before the catch-all: sys_construct's initialiser at stock's first read-only bytes (data.tsv). */
        fn_0b288.o(.rodata)
        *(.rodata)
        /* src/data.c's read-only tables in stock's order; stock's unread bytes around them are left out. */
        KEEP(*(.rodata.sin_lut))
        KEEP(*(.rodata.alarm_name_tab))
        KEEP(*(.rodata.err_name_tab))
        *(.rodata*)
        /* The units src/relocate_v2.tsv moves: after the read-only data (stock's is not in the image), so the
         * library code after the app keeps stock's addresses. */
        INCLUDE app_moved.ld
        . = ALIGN(4);
    } >FLASH AT>FLASH

    .fini :
    {
        KEEP(*(SORT_NONE(.fini)))
        . = ALIGN(4);
    } >FLASH AT>FLASH

    .preinit_array :
    {
        PROVIDE_HIDDEN(__preinit_array_start = .);
        KEEP(*(.preinit_array))
        PROVIDE_HIDDEN(__preinit_array_end = .);
    } >FLASH AT>FLASH

    .init_array :
    {
        PROVIDE_HIDDEN(__init_array_start = .);
        KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*)))
        KEEP(*(.init_array))
        PROVIDE_HIDDEN(__init_array_end = .);
    } >FLASH AT>FLASH

    .fini_array :
    {
        PROVIDE_HIDDEN(__fini_array_start = .);
        KEEP(*(SORT_BY_INIT_PRIORITY(.fini_array.*)))
        KEEP(*(.fini_array))
        PROVIDE_HIDDEN(__fini_array_end = .);
    } >FLASH AT>FLASH

    .dalign :
    {
        . = ALIGN(4);
        PROVIDE(_data_vma = .);
    } >RAM AT>FLASH

    .dlalign :
    {
        . = ALIGN(4);
        PROVIDE(_data_lma = .);
    } >FLASH AT>FLASH

    .data :
    {
        /* Creality's .data objects at stock's addresses, in stock's order (src/data.c, data.tsv). */
        KEEP(*(.data.ctrl))
        KEEP(*(.data.drv))
        KEEP(*(.data.enc))
        KEEP(*(.data.store))
        KEEP(*(.data.logger))
        KEEP(*(.data.mcu))
        KEEP(*(.data.motor))
        KEEP(*(.data.sys))
        *(.data .data.*)
        . = ALIGN(8);
        PROVIDE(__global_pointer$ = . + 0x800);
        KEEP(*(.sdata.store_erase_flag))
        KEEP(*(.sdata.help_list_step))
        *(.sdata .sdata.*)
        *(.sdata2.*)
        . = ALIGN(8);
        *(.srodata.cst16)
        *(.srodata.cst8)
        *(.srodata.cst4)
        *(.srodata.cst2)
        *(.srodata .srodata.*)
        . = ALIGN(4);
        PROVIDE(_edata = .);
    } >RAM AT>FLASH

    .bss :
    {
        . = ALIGN(4);
        PROVIDE(_sbss = .);
        /* app.S's small statics and their C definitions by name, in stock order (app.S, "From here each small static"). */
        KEEP(*(.sbss.user1_standin))
        KEEP(*(.sbss.rs485_out_len))
        KEEP(*(.sbss.ftoa_idx))
        KEEP(*(.sbss.store_erase_addr))
        KEEP(*(.sbss.store_tick))
        KEEP(*(.sbss.store_peek))
        KEEP(*(.sbss.rl_src))
        KEEP(*(.sbss.control_toggle_frame))
        KEEP(*(.sbss.control_toggle_shell))
        KEEP(*(.sbss.help_show_sub))
        KEEP(*(.sbss.adc_cal_sum_a))
        KEEP(*(.sbss.adc_cal_sum_b))
        KEEP(*(.sbss.help_show_pos))
        KEEP(*(.sbss.rl_dst))
        KEEP(*(.sbss.adc_cal_state))
        KEEP(*(.sbss.version_line))
        KEEP(*(.sbss.adc_cal_count))
        KEEP(*(.sbss.help_show_chunk))
        KEEP(*(.sbss.help_show_step))
        KEEP(*(.sbss.help_show_len))
        KEEP(*(.sbss.ident_retry))
        KEEP(*(.sbss.user1_pad_end))
        *(.sbss*)
        *(.bss*)
        *(COMMON*)
        . = ALIGN(4);
        PROVIDE(_ebss = .);
    } >RAM AT>FLASH

    PROVIDE(_end = _ebss);
    PROVIDE(end = .);

    .stack ORIGIN(RAM) + LENGTH(RAM) - __stack_size :
    {
        PROVIDE(_heap_end = .);
        . = ALIGN(4);
        PROVIDE(_susrstack = .);
        . = . + __stack_size;
        PROVIDE(_eusrstack = .);
    } >RAM

    /* Stock has no highcode (start = end below). Its load address 0x20000 is past FLASH, in no region, so ld's FLASH
     * length check does not see it: the ASSERT after SECTIONS keeps it empty. */
    .highcode ORIGIN(RAM) + LENGTH(RAM) : AT(0x20000)
    {
        KEEP(*(.highcode .highcode.*))
    }
}

/* The values stock's start-up loads for its highcode copy (build.sh's patch, stock 0x374c-0x3760): start = end. */
PROVIDE(_highcode_lma = 0x20000);
PROVIDE(_highcode_vma_start = ORIGIN(RAM) + LENGTH(RAM));
PROVIDE(_highcode_vma_end = ORIGIN(RAM) + LENGTH(RAM));
ASSERT(SIZEOF(.highcode) == 0, "mot.ld: .highcode would load at 0x20000, past FLASH")
