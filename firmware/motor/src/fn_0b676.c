/* mot_023 0xb676, sys+0xa74: the angle past the electrical offset, (position - elec_offset) times rad_per_count.
 * GPLv3. */
#include "sys.h"

float sys_elec_angle(Sys *self)
{
    return (self->pos - self->elec_offset) * self->rad_per_count;
}
