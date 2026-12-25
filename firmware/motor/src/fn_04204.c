/* mot_023 0x4204, HAL slot +0xbc: SysTick ticks per microsecond and millisecond at HCLK/8, WCH's Delay_Init shape. GPLv3. */
#include "mcu.h"

void mcu_delay_init(Mcu *self)
{
    self->ticks_per_us = self->hclk / 8000000;
    self->ticks_per_ms = (uint16_t)self->ticks_per_us * 1000;
}
