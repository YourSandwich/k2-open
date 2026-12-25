/* mot_023 0x42bc, HAL slot +0xe0: one channel's PWM duty, kept in the object and written to TIM1's compare
 * register. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_set_duty(Mcu *self, uint8_t ch, float duty)
{
    switch (ch) {
    case 1:
        self->duty[0] = self->pwm_period * duty;
        TIM1->CH1CVR = self->duty[0];
        break;
    case 2:
        self->duty[1] = self->pwm_period * duty;
        TIM1->CH2CVR = self->duty[1];
        break;
    case 3:
        self->duty[2] = self->pwm_period * duty;
        TIM1->CH3CVR = self->duty[2];
        break;
    case 4:
        self->duty[3] = self->pwm_period * duty;
        TIM1->CH4CVR = self->duty[3];
        break;
    default:
        break;
    }
}
