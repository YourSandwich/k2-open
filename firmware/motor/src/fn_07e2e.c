/* mot_023 0x7e2e, Alarm +0xb8. GPLv3. */
#include "alarm.h"

void alarm_set(Alarm *self, uint32_t bits)
{
    self->alarm |= bits;
}
