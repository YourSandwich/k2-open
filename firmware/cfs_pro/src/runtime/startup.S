/* CFS-Pro board reference: the vendor start-up's two rows (0x08019418-0x08019462): copy .data from flash, zero .bss,
 * then SystemInit, __libc_init_array and main; any other exception loops. GPLv3. */
    .syntax unified
    .cpu cortex-m4
    .thumb

    .section .text.Reset_Handler, "ax", %progbits
    .global Reset_Handler
    .type Reset_Handler, %function
Reset_Handler:
    movs r1, #0
    b copy_check
copy_word:
    ldr r3, =_sidata
    ldr r3, [r3, r1]
    str r3, [r0, r1]
    adds r1, #4
copy_check:
    ldr r0, =_sdata
    ldr r3, =_edata
    adds r2, r0, r1
    cmp r2, r3
    bcc copy_word
    ldr r2, =_sbss
    b zero_check
zero_word:
    movs r3, #0
    str r3, [r2], #4
zero_check:
    ldr r3, =_ebss
    cmp r2, r3
    bcc zero_word
    bl SystemInit
    bl __libc_init_array
    bl main
    bx lr
    .pool
    .size Reset_Handler, . - Reset_Handler

    .section .text.Default_Handler, "ax", %progbits
    .global Default_Handler
    .type Default_Handler, %function
Default_Handler:
loop_forever:
    b loop_forever
    .size Default_Handler, . - Default_Handler

/* The vector table, exceptions first, then the 60 interrupts of the chip. */
    .section .isr_vector, "a", %progbits
    .weak USBD_LP_CAN0_RX0_IRQHandler
    .set USBD_LP_CAN0_RX0_IRQHandler, Default_Handler
    .word _estack
    .word Reset_Handler
    .word NMI_Handler
    .word HardFault_Handler
    .word MemManage_Handler
    .word BusFault_Handler
    .word UsageFault_Handler
    .rept 4
    .word 0
    .endr
    .word SVC_Handler
    .word DebugMon_Handler
    .word 0
    .word PendSV_Handler
    .word SysTick_Handler
    .rept 6
    .word Default_Handler
    .endr
    .word EXTI0_IRQHandler
    .word EXTI1_IRQHandler
    .word EXTI2_IRQHandler
    .word EXTI3_IRQHandler
    .word EXTI4_IRQHandler
    .word Default_Handler
    .word DMA0_Channel1_IRQHandler
    .rept 7
    .word Default_Handler
    .endr
    .word USBD_LP_CAN0_RX0_IRQHandler
    .rept 2
    .word Default_Handler
    .endr
    .word EXTI5_9_IRQHandler
    .rept 6
    .word Default_Handler
    .endr
    .word TIMER3_IRQHandler
    .rept 6
    .word Default_Handler
    .endr
    .word USART0_IRQHandler
    .rept 2
    .word Default_Handler
    .endr
    .word EXTI10_15_IRQHandler
    .rept 9
    .word Default_Handler
    .endr
    .word TIMER4_IRQHandler
    .rept 3
    .word Default_Handler
    .endr
    .word TIMER5_IRQHandler
    .word TIMER6_IRQHandler
    .rept 4
    .word Default_Handler
    .endr

/* What the boot loader and the updater read: the version; the build adds a CRC-16 and the size. */
    .section .app_header, "a", %progbits
    .ascii "cfs6_236_000"
    .space 20
