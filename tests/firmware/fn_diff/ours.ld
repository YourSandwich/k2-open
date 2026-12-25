/* fn_diff: ours linked beside the stock image; fn_diff.sh pins every symbol ours does not define to its stock address. */
SECTIONS
{
    . = 0x08100000;
    .text : { *(.text .text.*) }
    .rodata : { *(.rodata .rodata.*) }
}
