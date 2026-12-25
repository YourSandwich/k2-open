/* mot_023 0x97c4 (installed by 0x66f6): Dq's init: its five methods and dq_set_mode's scale for the current mode
 * inline; returns 1. GPLv3. */
#include "ctrl.h"

uint8_t dq_init(Dq *self)
{
    self->clarke = dq_clarke;
    self->iclarke = dq_iclarke;
    self->park = dq_park;
    self->ipark = dq_ipark;
    self->set_mode = dq_set_mode;
    switch (self->mode) {
    case 0:
        self->scale = 0.666666667f;
        break;
    case 1:
        self->scale = 0.816497f;
        break;
    }
    return 1;
}
