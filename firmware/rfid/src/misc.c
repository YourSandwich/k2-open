/* RFID board reference: the NVIC driver calls the image makes (0x08004ed8-0x08004f08). Follows GigaDevice's GD32E23x
 * firmware library, Copyright (c) 2020, GigaDevice Semiconductor Inc. (BSD, firmware/LICENSE.gigadevice), as far as the
 * image's code allows. GPLv3. */
#include "rfd0.h"

void nvic_irq_enable(uint8_t nvic_irq, uint8_t nvic_irq_priority)
{
    __NVIC_SetPriority((IRQn_Type)nvic_irq, (uint32_t)nvic_irq_priority);
    __NVIC_EnableIRQ((IRQn_Type)nvic_irq);
}

/* Never returns: stock's has no frame, only the call (0x08004f02); the app's callers see a plain prototype. */
__attribute__((noreturn)) void nvic_system_reset(void)
{
    __NVIC_SystemReset();
}

void nvic_vector_table_set(uint32_t nvic_vict_tab, uint32_t offset)
{
    SCB_VTOR = (nvic_vict_tab) | (offset & NVIC_VECTTAB_OFFSET_MASK);
    __builtin_arm_dsb(0xF);
}
