/* Creality's interrupt handlers of the motor app, mot_023 0x3442-0x3598 in the User group. GPLv3. */
#include "sys.h"

void NMI_Handler(void) __attribute__((interrupt("WCH-Interrupt-fast")));
void HardFault_Handler(void) __attribute__((interrupt("WCH-Interrupt-fast")));
void TIM1_UP_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));
void EXTI4_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));
void EXTI9_5_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));
void SW_Handler(void) __attribute__((interrupt("WCH-Interrupt-fast")));

void NMI_Handler(void)
{
}

void HardFault_Handler(void)
{
    while (1) {
    }
}

void TIM1_UP_IRQHandler(void)
{
    sys.control_step((Sys *)&sys);
}

void EXTI4_IRQHandler(void)
{
    sys.exti_step((Sys *)&sys);
}

void EXTI9_5_IRQHandler(void)
{
    sys.exti_step((Sys *)&sys);
}

/* Address 0 is the bootloader's start (mot_023.md, vector 14). */
void SW_Handler(void)
{
    __asm("li  a6, 0x0");
    __asm("jr  a6");
    while (1) {
    }
}
