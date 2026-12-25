/* mot_023 0x9446, Filter +0x2c: tau = 1 / (2 pi fc), alpha = tau / (tau + ts). GPLv3. */
#include "ctrl.h"

void filter_rescale(Filter *self)
{
    self->tau = 0.159154943f / self->fc;
    self->alpha = self->tau / (self->tau + self->ts);
}
