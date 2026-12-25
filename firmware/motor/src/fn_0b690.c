/* mot_023 0xb690, sys+0xa78: the speed over the last ten calls, from a ring of ten positions; a step of more than half
 * a turn is taken as a wrap. 0.62831855 is 2 pi / 10, the result in rad per PWM period. GPLv3. */
#include "enc.h"
#include "sys.h"

float sys_speed(Sys *self)
{
    uint16_t i = self->speed_idx;
    int32_t d = self->pos - self->pos_hist[i];
    int32_t cpt = self->enc->counts_per_turn;
    float speed;

    if (d > cpt >> 1) {
        d -= cpt;
    } else if (d < -cpt >> 1) {
        d += cpt;
    }
    speed = (float)d / cpt * 0.62831855f / self->mcu->pwm_period_s;
    self->pos_hist[i] = self->pos;
    self->speed_idx = (i + 1) % 10;
    return speed;
}
