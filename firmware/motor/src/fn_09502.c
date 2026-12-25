/* mot_023 0x9502, Notch +0x54: bilinear coefficients scaled by ts^2, with A = (2 pi freq ts)^2 and B = 6 pi freq_d ts:
 * den = 4 + B + A, b0/b2 = (4 + A +/- ratio B) / den, b1 = (2 A - 8) / den, a1 = (8 - 2 A) / den,
 * a2 = (B - 4 - A) / den. GPLv3. */
#include "ctrl.h"

void notch_rescale(Notch *self)
{
    float wt = self->freq * self->ts;
    float a = wt * wt * 39.47842f;
    float b = self->freq_d * self->ts * 18.8495559f;
    float inv = 1.0f / (b + 4.0f + a);

    self->w = self->freq * 6.2831855f;
    self->w_d = self->freq_d * 6.2831855f;
    self->b0 = (self->ratio * b + a + 4.0f) * inv;
    self->b1 = (2.0f * a - 8.0f) * inv;
    self->b2 = (a + 4.0f - self->ratio * b) * inv;
    self->a1 = (-2.0f * a + 8.0f) * inv;
    self->a2 = (b - 4.0f - a) * inv;
}
