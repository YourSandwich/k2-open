/* mot_023 0x7f8e, Alarm +0xa8: with reporting on in mode 1, prints the alarm bits and the names of the bits that differ
 * from alarm_prev (which this does not update). GPLv3. */
#include <stdio.h>
#include "alarm.h"
#include "out.h"

void alarm_report(Alarm *self)
{
    int i;

    if (self->report_en && self->report_mode == 1 && self->alarm != self->alarm_prev) {
        sprintf(out_text, "[%#x]:\r\n", self->alarm);
        out_puts(out_text);
        for (i = 0; i < 32; i++) {
            if (((self->alarm ^ self->alarm_prev) >> i) & 1) {
                sprintf(out_text, "%s\r\n", self->alarm_names[i]);
                out_puts(out_text);
            }
        }
    }
}
