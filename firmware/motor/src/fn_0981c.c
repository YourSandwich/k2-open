/* mot_023 0x981c, Leso +0x15c: sets the three states and their previous values. GPLv3. */
#include "ctrl.h"

void leso_reset(Leso *self, float z1, float z2, float z3)
{
    self->z1 = z1;
    self->z2 = z2;
    self->z3 = z3;
    self->z1_prev = z1;
    self->z2_prev = z2;
    self->z3_prev = z3;
}
