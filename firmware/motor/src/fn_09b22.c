/* mot_023 0x9b22, Td +0x9c: Fhan's step h = ts h_mult, then Fhan's own rescale. GPLv3. */
#include "ctrl.h"

void td_rescale(Td *self)
{
    self->fhan.h = self->ts * self->h_mult;
    self->fhan.rescale(&self->fhan);
}
