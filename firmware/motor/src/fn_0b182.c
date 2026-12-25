/* mot_023 0xb182, called by sys's rebuild methods: the task runs every task_steps PWM periods (at least one) with its
 * period rounded down to that; the periods at +0x140 and +0x144 and ctrl's ts and ts_cur take the PWM period. GPLv3. */
#include "ctrl.h"
#include "sys.h"

void sys_timing_update(Sys *self)
{
    float pwm = self->pwm_period_s;

    if (pwm < self->task_period_s) {
        self->task_steps = self->task_period_s / pwm;
        self->task_period_s = self->task_steps * pwm;
    } else {
        self->task_steps = 1;
        self->task_period_s = pwm;
    }
    self->period_140_s = pwm;
    self->period_144_s = pwm;
    self->ctrl->ts = pwm;
    self->ctrl->ts_cur = pwm;
}
