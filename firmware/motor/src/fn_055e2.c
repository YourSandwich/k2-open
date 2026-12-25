/* mot_023 0x55e2, HAL slot +0x60. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

uint8_t hal_tim1_update_pending(void)
{
    return TIM_GetITStatus(TIM1, TIM_IT_Update);
}
