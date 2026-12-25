/* mot_023 0x481c, HAL slot +0x17c. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_tim1_update_clear(void)
{
    TIM1->INTFR = (uint16_t)~TIM_IT_Update;
}
