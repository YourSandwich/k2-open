/* mot_023 0x911c (installed by 0x6554): Fhan's init: its two methods and fhan_rescale's coefficients inline.
 * GPLv3. */
#include "fhan.h"

void fhan_init(Fhan *self)
{
    self->step = fhan_step;
    self->rescale = fhan_rescale;
    self->w = self->f * 6.2831855f;
    self->r = self->w * self->w * 0.76946753f;
    self->d = self->r * self->h;
    self->d0 = self->h * self->d;
    self->d2 = self->d * self->d;
    self->r8 = self->r * 8.0f;
    self->k = -self->r / self->d;
    self->d_half = self->d * 0.5f;
}
