/* mot_023 0x541a, HAL slot +0xe8. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_tim1_update_irq_on(void)
{
    TIM_ITConfig(TIM1, TIM_IT_Update, ENABLE);
}
