/* mot_023 0x7e22, Alarm +0xb4. GPLv3. */
#include "alarm.h"

void alarm_clear_err(Alarm *self, uint32_t bits)
{
    self->err &= ~bits;
}
