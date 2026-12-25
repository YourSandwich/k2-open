/* mot_023 0x7e3e, Alarm +0xc0: the four time limits in control periods (by a reciprocal, as stock). GPLv3. */
#include "alarm.h"

void alarm_rescale(Alarm *self)
{
    float k = 1.0f / self->ctrl_period_s;

    self->limit_20 = k * self->continuous_overcurrent_time_s;
    self->limit_28 = k * self->continuous_overcurrent_clear_time_s;
    self->limit_30 = k * self->speed_over_limit_time_s;
    self->limit_38 = k * self->pos_tracking_error_time_s;
}
