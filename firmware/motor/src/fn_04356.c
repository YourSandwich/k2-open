/* mot_023 0x4356, HAL slot +0xe4. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_set_duties(Mcu *self, float a, float b, float c, float d)
{
    uint16_t period = self->pwm_period;

    self->duty[0] = period * a;
    self->duty[1] = period * b;
    self->duty[2] = period * c;
    self->duty[3] = period * d;
    TIM1->CH1CVR = self->duty[0];
    TIM1->CH2CVR = self->duty[1];
    TIM1->CH3CVR = self->duty[2];
    TIM1->CH4CVR = self->duty[3];
}
