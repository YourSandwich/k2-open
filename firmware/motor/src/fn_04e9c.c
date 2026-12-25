/* mot_023 0x4e9c, HAL slot +0x148. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_step_count_up(void)
{
    TIM_CounterModeConfig(TIM3, TIM_CounterMode_Up);
}
