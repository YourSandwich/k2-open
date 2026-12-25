/* mot_023 0x9c0e (installed by 0x65a4 and 0x66d2): Td's init: its rescale, its step unless keep_step, Fhan's init,
 * then the rescale through the slot. GPLv3. */
#include "ctrl.h"

void td_init(Td *self)
{
    self->rescale = td_rescale;
    if (!self->keep_step) {
        self->step = td_step;
    }
    self->fhan.init(&self->fhan);
    self->rescale(self);
}
