/* mot_023 0xe1b8, sys+0xa48, the TIM1 update body: on a counting-up update starts the injected ADC conversion, counts
 * tim1_steps modulo task_steps (flagging the task and drv's pin at 0) and runs one FOC cycle. GPLv3. */
#include "drv.h"
#include "sys.h"

void sys_control_step(Sys *self)
{
    if (self->mcu->tim1_update_pending()) {
        if (self->mcu->tim1_counting_down() == 0) {
            self->mcu->adc_start_injected();
            self->tim1_steps = (self->tim1_steps + 1) % self->task_steps;
            if (self->tim1_steps == 0) {
                self->task_due = 1;
                self->drv->pin_128_high(self->drv);
            }
            self->foc_cycle(self);
        }
        self->mcu->tim1_update_clear();
    }
}
