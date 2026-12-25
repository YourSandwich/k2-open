/* RFID board reference: the link of our rfd0 app (firmware/rfid/README.md). The app
 * starts at 0x08003000 behind the bootloader; the header sits at file offset 0x200; RAM is what stock's image uses,
 * 0x20000000-0x2000098f, the stack at its top. The region table is what __scatterload walks. GPLv3. */
ENTRY(Reset_Handler)

MEMORY
{
    FLASH (rx) : ORIGIN = 0x08003000, LENGTH = 0xD000
    RAM (rwx) : ORIGIN = 0x20000000, LENGTH = 0x990
}

PHDRS
{
    text PT_LOAD;
    data PT_LOAD;
    bss PT_LOAD;
}

SECTIONS
{
    .text :
    {
        KEEP(*(.vectors))
        /* Below the header as in stock: start-up, memory routines, float helpers, the looping handlers. */
        *(.text.__main) *(.text.call_main) *(.text.Reset_Handler) *(.text.Default_Handler)
        *(.text.__aeabi_memcpy) *(.text.__aeabi_memset) *(.text.__aeabi_memclr) *(.text.memset)
        *(.text.__aeabi_fmul) *(.text.__aeabi_ui2f) *(.text.__aeabi_dsub)
        *(.text.HardFault_Handler) *(.text.NMI_Handler) *(.text.PendSV_Handler)
        . = ORIGIN(FLASH) + 0x200;
        KEEP(*(.app_header))
        *(SORT_BY_NAME(.text.*))
        *(SORT_BY_NAME(.rodata.*))
        . = ALIGN(4);
        region_table = .;
        LONG(LOADADDR(.data)) LONG(ADDR(.data)) LONG(SIZEOF(.data)) LONG(scatterload_copy & 0xFFFFFFFE)
        LONG(LOADADDR(.data) + SIZEOF(.data)) LONG(ADDR(.bss)) LONG(SIZEOF(.bss)) LONG(scatterload_zeroinit & 0xFFFFFFFE)
        region_table_end = .;
    } > FLASH :text

    /* RAM as stock's image lays it out: each object at the address stock's own code loads for it (ram.tsv names
     * the load); an object not listed lands past the stack and fails the link. */
    .data : ALIGN(4)
    {
        . = 0x20000000; *(.bss.__stdout)
        . = 0x20000004; *(.data.SystemCoreClock)
        . = 0x20000008; *(.data.last_auth_sector)
        . = 0x2000000c; *(.data.crypto_on)
        . = 0x20000010;
    } > RAM AT > FLASH :data

    .bss (NOLOAD) :
    {
        . = 0x20000010; *(.bss.picc_a)
        . = 0x2000001c; *(.bss.rx_idle_ticks)
        . = 0x20000020; *(.bss.round_keys)
        . = 0x200000d0; *(.bss.fac_ms)
        . = 0x200000d4; *(.bss.fac_us)
        . = 0x200000d8; *(.bss.delay_count)
        . = 0x200000dc; *(.bss.rx_ring_tail)
        . = 0x200000e0; *(.bss.rx_frame)
        . = 0x20000150; *(.bss.rx_ring_head)
        . = 0x20000152; *(.bss.rfid_store)
        . = 0x2000017b; *(.bss.rfid_info_valid)
        . = 0x2000017c; *(.bss.rx_ring)
        . = 0x2000057c; *(.bss.rx_ring_full)
        . = 0x2000057d; *(.bss.rx_head)
        . = 0x2000057f; *(.bss.rfid_poll_state)
        . = 0x20000580; *(.bss.chip_id)
        . = 0x2000058c; *(.bss.rx_head_state)
        . = 0x20000590; *(.stack)
        *(.data.* .bss.* COMMON)
    } > RAM :bss

    /* Stock has no unwind index; clang marks every function cannot-unwind there. */
    /DISCARD/ : { *(.ARM.exidx*) }
}
