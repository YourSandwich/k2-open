/* RFID board reference, MicroLIB part written from the image (0x080030cc, 0x080030d4): __main sets the stack and
 * runs __scatterload, which ends in call_main's jump to main. Assembly: no C runs before the stack is set. GPLv3. */
    .syntax unified
    .cpu cortex-m23
    .thumb

    .section .text.__main, "ax", %progbits
    .p2align 1
    .global __main
    .type __main, %function
__main:
    ldr r0, =__initial_sp
    mov sp, r0
    bl __scatterload
    .size __main, . - __main

    .section .text.call_main, "ax", %progbits
    .p2align 1
    .global call_main
    .type call_main, %function
call_main:
    ldr r0, =main
    bx r0
    .size call_main, . - call_main
