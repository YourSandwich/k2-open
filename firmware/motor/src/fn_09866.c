/* mot_023 0x9866, Leso +0x158: one observer step: td on y, the error against td's output advanced by delay steps
 * (wrapped to +-pi with wrap set), fal of it from both tables, Euler on z1..z3 (z1 wrapped to [0, 2 pi)). A disabled
 * observer holds z1 = y and z2 = z3 = 0. GPLv3. */
#include "ctrl.h"

void leso_step(Leso *self)
{
    if (!self->en) {
        self->z1 = self->y;
        self->z2 = 0.0f;
        self->z3 = 0.0f;
        return;
    }
    self->td.in = self->y;
    self->td.step(&self->td);
    self->z1_prev = self->z1;
    self->z2_prev = self->z2;
    self->z3_prev = self->z3;
    self->e = self->z1 - self->td.out_x1 - self->delay * self->td.ts * self->td.out_v;
    if (self->wrap) {
        if (self->e > 3.14159265f) {
            self->e -= 6.2831855f;
        } else if (self->e < -3.14159265f) {
            self->e += 6.2831855f;
        }
    }
    self->fal1.eval(&self->fal1, self->e);
    self->fal2.eval(&self->fal2, self->e);
    self->z1 = self->z1_prev + self->ts * (self->z2_prev - self->beta1 * self->e);
    self->z2 = self->z2_prev + self->ts * (self->z3_prev + self->b0 * self->u - self->beta2 * self->fal1.out);
    self->z3 = self->z3_prev - self->ts * self->beta3 * self->fal2.out;
    if (self->wrap) {
        if (self->z1 >= 6.2831855f) {
            self->z1 -= 6.2831855f;
        } else if (self->z1 < 0.0f) {
            self->z1 += 6.2831855f;
        }
    }
}
