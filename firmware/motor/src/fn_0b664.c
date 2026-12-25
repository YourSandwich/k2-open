/* mot_023 0xb664, sys+0xa70: the mechanical angle, the position in counts times rad_per_count. GPLv3. */
#include "sys.h"

float sys_mech_angle(Sys *self)
{
    return self->pos * self->rad_per_count;
}
