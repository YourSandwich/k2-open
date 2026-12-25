/* mot_023 0x95c8 (installed by 0x6656, 0x6666, 0x6676): Notch's init: its three methods and notch_rescale's
 * coefficients inline. GPLv3. */
#include "ctrl.h"

void notch_init(Notch *self)
{
    float wt = self->freq * self->ts;
    float a = wt * wt * 39.47842f;
    float b = self->freq_d * self->ts * 18.8495559f;
    float inv = 1.0f / (b + 4.0f + a);

    self->fn = notch_fn;
    self->reset = notch_reset;
    self->rescale = notch_rescale;
    self->w = self->freq * 6.2831855f;
    self->w_d = self->freq_d * 6.2831855f;
    self->b0 = (self->ratio * b + a + 4.0f) * inv;
    self->b1 = (2.0f * a - 8.0f) * inv;
    self->b2 = (a + 4.0f - self->ratio * b) * inv;
    self->a1 = (-2.0f * a + 8.0f) * inv;
    self->a2 = (b - 4.0f - a) * inv;
}
