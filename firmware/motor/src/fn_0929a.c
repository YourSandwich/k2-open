/* mot_023 0x929a, Biquad +0x50: the coefficients from freq, ts, k and the two dampings, with W = pi freq ts:
 * den = 1 + 2 zeta_a W + W^2, b0/b2 = (W^2 + k -/+ 2 zeta_b W sqrt(k)) / den in double, b1 = 2 (W^2 - k) / den,
 * a1 = (2 - 2 W^2) / den, a2 = (2 zeta_a W - 1 - W^2) / den. GPLv3. */
#include <math.h>
#include "ctrl.h"

void biquad_rescale(Biquad *self)
{
    float k = self->k;
    float w = self->ts * self->freq;
    float w2 = w * w * 9.869605f;
    float za = self->zeta_a * 6.2831855f;
    double p = sqrt(1.0f / k) * (double)(k * self->zeta_b * 6.2831855f * w);
    double q = (double)w2 + (double)k;
    float den = w * za + 1.0f + w2;
    float inv = 1.0f / den;
    double inv_d = 1.0 / den;

    self->b0 = (q - p) * inv_d;
    self->b1 = 2.0f * (w2 - k) * inv;
    self->b2 = (p + q) * inv_d;
    self->a1 = (2.0f - 2.0f * w2) * inv;
    self->a2 = (w * za - 1.0f - w2) * inv;
}
