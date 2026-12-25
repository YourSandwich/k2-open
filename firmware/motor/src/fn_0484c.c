/* mot_023 0x484c, HAL slot +0x84. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_clock_reset(Mcu *self)
{
    RCC->CTLR |= (uint32_t)0x00000001;
    RCC->CFGR0 &= (uint32_t)0xF0FF0000;
    RCC->CTLR &= (uint32_t)0xFEF6FFFF;
    RCC->CTLR &= (uint32_t)0xFFFBFFFF;
    RCC->CFGR0 &= (uint32_t)0xFF80FFFF;
    RCC->INTR = 0x009F0000;
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
}
