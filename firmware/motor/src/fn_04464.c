/* mot_023 0x4464, HAL slot +0xf0. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_irq_disable(void)
{
    NVIC_DisableIRQ(TIM1_UP_IRQn);
    NVIC_DisableIRQ(EXTI4_IRQn);
}
