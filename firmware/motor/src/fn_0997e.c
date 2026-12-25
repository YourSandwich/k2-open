/* mot_023 0x997e (installed by 0x6574): Leso's init: its three methods, the inits of td and both fal tables, then the
 * rescale through the slot. GPLv3. */
#include "ctrl.h"

void leso_init(Leso *self)
{
    self->step = leso_step;
    self->reset = leso_reset;
    self->rescale = leso_rescale;
    self->td.init(&self->td);
    self->fal1.init(&self->fal1);
    self->fal2.init(&self->fal2);
    self->rescale(self);
}
