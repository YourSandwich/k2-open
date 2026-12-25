/* mot_023 0x4cba, HAL slot +0x130. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_step_timer_on(void)
{
    TIM_Cmd(TIM3, ENABLE);
}
