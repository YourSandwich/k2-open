/* mot_023 0x4c72, HAL slot +0xd4: TIM1 and TIM3 on (sys_init passes 1; stock never reads it). GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_timers_on(uint8_t on)
{
    TIM_Cmd(TIM1, ENABLE);
    TIM_Cmd(TIM3, ENABLE);
}
