/* mot_023 0xba68, sys+0xa04: clears the flags at sys+0x14c and sys+0x42. GPLv3. */
#include "sys.h"

void sys_clear_flags(Sys *self)
{
    self->status.all = 0;
    self->u16_42 = 0;
}
