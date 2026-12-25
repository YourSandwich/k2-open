/* mot_023 0x93ea (installed by 0x668a and 0x66b6): Biquad's init: its three methods, then the coefficients.
 * GPLv3. */
#include "ctrl.h"

void biquad_init(Biquad *self)
{
    self->fn = biquad_step;
    self->reset = biquad_reset;
    self->rescale = biquad_rescale;
    biquad_rescale(self);
}
