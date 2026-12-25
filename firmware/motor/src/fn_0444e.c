/* mot_023 0x444e, HAL slot +0xec. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_irq_enable(void)
{
    NVIC_EnableIRQ(TIM1_UP_IRQn);
    NVIC_EnableIRQ(EXTI4_IRQn);
}
