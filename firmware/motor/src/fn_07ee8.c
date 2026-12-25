/* mot_023 0x7ee8, Alarm +0xc8: prints the error bits, then the name of each of the three set. GPLv3. */
#include <stdio.h>
#include "alarm.h"
#include "out.h"

void alarm_print_err(Alarm *self, uint32_t bits)
{
    int i;

    sprintf(out_text, "[%#x]:\r\n", bits);
    out_puts(out_text);
    for (i = 0; i < 3; i++) {
        if ((bits >> i) & 1) {
            sprintf(out_text, "%s\r\n", self->err_names[i]);
            out_puts(out_text);
        }
    }
}
