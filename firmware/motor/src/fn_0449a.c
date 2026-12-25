/* mot_023 0x449a, HAL slot +0x12c. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_step_count_add(uint16_t n)
{
#if MOT_VARIANT == 22
    /* mot_022 adds to TIM4's counter though its step counter is TIM3 (notes/issues/motor_control_wrapper.md). */
    TIM4->CNT = TIM4->CNT + n;
#else
    TIM3->CNT = TIM3->CNT + n;
#endif
}
