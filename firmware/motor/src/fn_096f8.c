/* mot_023 0x96f8, Dq +0x4c: mode 0 takes the amplitude-invariant scale 2/3, mode 1 the power-invariant sqrt(2/3).
 * GPLv3. */
#include "ctrl.h"

void dq_set_mode(Dq *self, uint32_t mode)
{
    self->mode = mode;
    switch (mode) {
    case 0:
        self->scale = 0.666666667f;
        break;
    case 1:
        self->scale = 0.816497f;
        break;
    }
}
