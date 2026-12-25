/* mot_023 0x4cd0, HAL slot +0x134. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_step_timer_off(void)
{
    TIM_Cmd(TIM3, DISABLE);
}
