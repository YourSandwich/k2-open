/* mot_023 0x4828, HAL slot +0x68. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

uint16_t hal_tim1_counting_down(void)
{
    return TIM1->CTLR1 & TIM_DIR;
}
