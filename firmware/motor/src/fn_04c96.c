/* mot_023 0x4c96, HAL slot +0xd8. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_timers_off(void)
{
    TIM_Cmd(TIM1, DISABLE);
    TIM_Cmd(TIM3, DISABLE);
}
