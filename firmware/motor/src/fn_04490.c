/* mot_023 0x4490, HAL slot +0x124. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_step_count_clear(void)
{
#if MOT_VARIANT == 22
    /* mot_022 clears TIM4's counter though its step counter is TIM3 (notes/issues/motor_control_wrapper.md). */
    TIM4->CNT = 0;
#else
    TIM3->CNT = 0;
#endif
}
