/* mot_023 0x8ffe, Fhan +0x54: the coefficients from f and h (r = (2 pi f)^2 * 0.76946753, d = r h, ...). GPLv3. */
#include "fhan.h"

void fhan_rescale(Fhan *self)
{
    self->w = self->f * 6.2831855f;
    self->r = self->w * self->w * 0.76946753f;
    self->d = self->r * self->h;
    self->d0 = self->h * self->d;
    self->d2 = self->d * self->d;
    self->r8 = self->r * 8.0f;
    self->k = -self->r / self->d;
    self->d_half = self->d * 0.5f;
}
