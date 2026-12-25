/* mot_023 0x8008, Alarm +0xac: alarm_report for the three error bits. GPLv3. */
#include <stdio.h>
#include "alarm.h"
#include "out.h"

void alarm_report_err(Alarm *self)
{
    int i;

    if (self->report_en && self->report_mode == 1 && self->err != self->err_prev) {
        sprintf(out_text, "[%#x]:\r\n", self->err);
        out_puts(out_text);
        for (i = 0; i < 3; i++) {
            if (((self->err ^ self->err_prev) >> i) & 1) {
                sprintf(out_text, "%s\r\n", self->err_names[i]);
                out_puts(out_text);
            }
        }
    }
}
