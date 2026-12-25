/* mot_023 0x7e36, Alarm +0xbc. GPLv3. */
#include "alarm.h"

void alarm_set_err(Alarm *self, uint32_t bits)
{
    self->err |= bits;
}
