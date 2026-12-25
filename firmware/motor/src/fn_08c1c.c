/* mot_023 0x8c1c: svpwm_direct with both legs switching: per phase r = (1 - |x|) / (ratio + 1), the driven leg gets
 * 1 - r and the other 1 - (r + |x|) clamped to 0..1; the input takes the bias, zero leaves both legs at 1. GPLv3. */
#include <math.h>
#include "svpwm.h"

/* Stock clamps lo = 1 - s through s itself: s above 1 or NaN gives 0, s below 0 gives 1. */
static inline float leg_lo(float s, float lo)
{
    if (!(s <= 1.0f)) {
        return 0.0f;
    }
    if (!(0.0f <= s)) {
        return 1.0f;
    }
    return lo;
}

void svpwm_direct_ratio(Svpwm *self)
{
    float a = self->in_a;
    float b = self->in_b;
    float ma = fabsf(a);
    float mb = fabsf(b);
    float k = self->ratio + 1.0f;
    float sa;
    float sb;

    self->r_a = (1.0f - ma) / k;
    self->r_b = (1.0f - mb) / k;
    sa = self->r_a + ma;
    sb = self->r_b + mb;
    self->lo_a = 1.0f - sa;
    self->lo_b = 1.0f - sb;
    if (a > 0.0f) {
        self->duty[0] = 1.0f - self->r_a;
        self->in_a = self->bias + a;
        self->duty[1] = leg_lo(sa, self->lo_a);
    } else if (a < 0.0f) {
        self->in_a = a - self->bias;
        self->duty[0] = leg_lo(sa, self->lo_a);
        self->duty[1] = 1.0f - self->r_a;
    } else {
        self->duty[0] = 1.0f;
        self->duty[1] = 1.0f;
    }
    if (b > 0.0f) {
        self->duty[2] = 1.0f - self->r_b;
        self->in_b = self->bias + b;
        self->duty[3] = leg_lo(sb, self->lo_b);
    } else if (b < 0.0f) {
        self->in_b = b - self->bias;
        self->duty[2] = leg_lo(sb, self->lo_b);
        self->duty[3] = 1.0f - self->r_b;
    } else {
        self->duty[2] = 1.0f;
        self->duty[3] = 1.0f;
    }
}
