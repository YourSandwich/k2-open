/* mot_023 0x4eb2, HAL slot +0x14c. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_step_count_down(void)
{
    TIM_CounterModeConfig(TIM3, TIM_CounterMode_Down);
}
