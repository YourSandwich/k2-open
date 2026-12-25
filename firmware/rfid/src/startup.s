/* RFID board reference: the start-up file, from the image (0x08003000-0x080030f4): 51 vectors, the reset handler
 * calling SystemInit then __main, five weak exception handlers that loop (the C ones replace them) and the handler for
 * every interrupt the app does not take. The 1 KiB stack ends at __initial_sp, the top of the zeroed RAM. Vector and
 * handler names are those of GigaDevice's start-up file, Copyright (c) 2012 ARM LIMITED (BSD,
 * firmware/LICENSE.gigadevice). GPLv3. */
    .syntax unified
    .cpu cortex-m23
    .thumb

    .section .stack, "aw", %nobits
    .p2align 3
    .space 0x400
    .global __initial_sp
__initial_sp:

    .section .vectors, "a", %progbits
    .p2align 2
    .global __Vectors
    .type __Vectors, %object
__Vectors:
    .word __initial_sp
    .word Reset_Handler
    .word NMI_Handler
    .word HardFault_Handler
    .word 0, 0, 0, 0, 0, 0, 0
    .word SVC_Handler
    .word 0, 0
    .word PendSV_Handler
    .word SysTick_Handler
    .word Default_Handler, Default_Handler, Default_Handler, Default_Handler
    .word Default_Handler, Default_Handler, Default_Handler, Default_Handler
    .word 0
    .word Default_Handler, Default_Handler, Default_Handler, Default_Handler, Default_Handler, Default_Handler
    .word 0
    .word Default_Handler
    .word TIMER5_IRQHandler
    .word 0
    .word Default_Handler, Default_Handler, Default_Handler, Default_Handler
    .word Default_Handler, Default_Handler, Default_Handler, Default_Handler
    .word USART0_IRQHandler
    .word Default_Handler
    .word 0, 0, 0
    .word Default_Handler
    .word 0
    .word Default_Handler
    .size __Vectors, . - __Vectors

    .section .text.Reset_Handler, "ax", %progbits
    .p2align 1
    .global Reset_Handler
    .type Reset_Handler, %function
Reset_Handler:
    ldr r0, =SystemInit
    blx r0
    ldr r0, =__main
    bx r0
    .weak NMI_Handler
    .type NMI_Handler, %function
NMI_Handler:
    b .
    .weak HardFault_Handler
    .type HardFault_Handler, %function
HardFault_Handler:
    b .
    .weak SVC_Handler
    .type SVC_Handler, %function
SVC_Handler:
    b .
    .weak PendSV_Handler
    .type PendSV_Handler, %function
PendSV_Handler:
    b .
    .weak SysTick_Handler
    .type SysTick_Handler, %function
SysTick_Handler:
    b .
    .size Reset_Handler, . - Reset_Handler
    /* Data, not code: the fill up to the word-aligned literal pool, where stock's Default_Handler sits. */
    .short 0

    .section .text.Default_Handler, "ax", %progbits
    .p2align 1
    .global Default_Handler
    .type Default_Handler, %function
Default_Handler:
    b .
    .size Default_Handler, . - Default_Handler
