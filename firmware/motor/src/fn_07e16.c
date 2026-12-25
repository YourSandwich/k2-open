/* mot_023 0x7e16, Alarm +0xb0. GPLv3. */
#include "alarm.h"

void alarm_clear(Alarm *self, uint32_t bits)
{
    self->alarm &= ~bits;
}
