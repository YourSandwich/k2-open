/* mot_023 0x9464 (installed by 0x6450, 0x64dc, 0x6528, 0x661c, 0x6620): Filter's init: its three methods and
 * filter_rescale's coefficients inline. GPLv3. */
#include "ctrl.h"

void filter_init(Filter *self)
{
    self->fn = filter_fn;
    self->reset = filter_reset;
    self->rescale = filter_rescale;
    self->tau = 0.159154943f / self->fc;
    self->alpha = self->tau / (self->tau + self->ts);
}
