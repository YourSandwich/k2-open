/* mot_023 0x7e80, Alarm +0xc4: prints the alarm bits, then the name of each one set. GPLv3. */
#include <stdio.h>
#include "alarm.h"
#include "out.h"

void alarm_print(Alarm *self, uint32_t bits)
{
    int i;

    sprintf(out_text, "[%#x]:\r\n", bits);
    out_puts(out_text);
    for (i = 0; i < 32; i++) {
        if ((bits >> i) & 1) {
            sprintf(out_text, "%s\r\n", self->alarm_names[i]);
            out_puts(out_text);
        }
    }
}
