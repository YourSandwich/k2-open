/* mot_023 0x7d8c, Pulse +0x60: sets the position and the total from an angle, mirrored when sys's motion_dir is not
 * positive; the whole turns restart at 0. GPLv3. */
#include "pulse.h"
#include "sys.h"

void pulse_set_angle(Pulse *self, float angle)
{
    if (sys.motion_dir <= 0.0f) {
        angle = 6.2831855f - angle;
    }
    self->turns = 0;
    self->pos = angle / self->rad_per_count;
    self->total = self->pos;
}
