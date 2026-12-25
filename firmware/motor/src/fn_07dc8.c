/* mot_023 0x7dc8: Pulse's init, installs its three methods and clears the counter (stored at its holder's +0x7e8 by
 * 0xb554). GPLv3. */
#include "pulse.h"

void pulse_init(Pulse *self)
{
    self->update = pulse_update;
    self->total = 0;
    self->raw_last = 0;
    self->raw = 0;
    self->rescale = pulse_rescale;
    self->set_angle = pulse_set_angle;
    self->modulus = self->microsteps * 200;
    self->rad_per_count = 6.2831855f / self->modulus;
}
