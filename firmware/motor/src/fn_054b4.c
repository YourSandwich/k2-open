/* mot_023 0x54b4, HAL slot +0x74. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

uint16_t hal_step_count(void)
{
    return TIM_GetCounter(TIM3);
}
