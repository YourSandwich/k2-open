/* mot_023 0x7d6c, Pulse +0x5c: counts per turn from the microsteps (200 full steps) and the angle of one count.
 * GPLv3. */
#include "pulse.h"

void pulse_rescale(Pulse *self)
{
    self->modulus = self->microsteps * 200;
    self->rad_per_count = 6.2831855f / self->modulus;
}
