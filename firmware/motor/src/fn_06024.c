/* mot_023 0x6024: the driver object's set-up: its methods and the LED's blink count (half a blink period in task
 * calls). Returns 1. GPLv3. */
#include "drv.h"

uint8_t drv_init(Drv *self)
{
    self->blink = drv_blink;
    self->adc_to_amps = drv_adc_to_amps;
    self->current_a = drv_current_a;
    self->current_b = drv_current_b;
    self->apply_duties = drv_apply_duties;
    self->pin_128_high = drv_pin_128_high;
    self->pin_128_low = drv_pin_128_low;
    self->read_vbus = drv_read_vbus;
    self->read_mcu_temp = drv_read_mcu_temp;
    self->blink_calls = self->blink_period_s * 0.5f / self->mcu->task_period_s;
    return 1;
}
