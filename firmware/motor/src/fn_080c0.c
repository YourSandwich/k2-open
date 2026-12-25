/* mot_023 0x80c0: the alarm object's init (stored at its holder's +0x490 by 0xb462): its nine methods, the two name
 * tables, and alarm_rescale's limits inline. GPLv3. */
#include "alarm.h"

void alarm_init(Alarm *self)
{
    float k;

    self->report = alarm_report;
    self->report_err = alarm_report_err;
    self->clear = alarm_clear;
    self->clear_err = alarm_clear_err;
    self->set = alarm_set;
    self->set_err = alarm_set_err;
    self->rescale = alarm_rescale;
    self->print = alarm_print;
    self->print_err = alarm_print_err;
    self->alarm_names = alarm_name_tab;
    self->err_names = err_name_tab;
    k = 1.0f / self->ctrl_period_s;
    self->limit_20 = k * self->continuous_overcurrent_time_s;
    self->limit_28 = k * self->continuous_overcurrent_clear_time_s;
    self->limit_30 = k * self->speed_over_limit_time_s;
    self->limit_38 = k * self->pos_tracking_error_time_s;
}
