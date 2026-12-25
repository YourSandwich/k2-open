/* mot_023 0x54c8, HAL slot +0x128. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_step_count_set(uint16_t n)
{
    TIM_SetCounter(TIM3, n);
}
