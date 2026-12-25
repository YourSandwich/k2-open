/* Ours for qk_diff.py, from 0x40000 in the flash window: code, string literals (their own section keeps SHF_STRINGS
 * for qk_diff.py's pointer rule), read-only data, then data. It never assigns __global_pointer$, so the --defsym of
 * stock's gp holds and ours relaxes against stock's statics as stock does. */
SECTIONS
{
    . = 0x40000;
    .text : { *(.text .text.*) }
    .rodata.str : { *(.rodata.str1.* .rodata.*.str1.*) }
    .rodata : { *(.rodata .rodata.* .srodata .srodata.*) }
    .data : { *(.data .data.* .sdata .sdata.*) }
    .bss : { *(.bss .bss.* .sbss .sbss.* COMMON) }
}
