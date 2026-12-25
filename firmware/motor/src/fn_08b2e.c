/* mot_023 0x8b2e: svpwm_direct active low: per phase the undriven leg stays at 1 and the driven one gets 1 minus the
 * biased size (written back to the input), 0 past 1; zero leaves both legs at 1. GPLv3. */
#include <math.h>
#include "svpwm.h"

void svpwm_direct_inv(Svpwm *self)
{
    if (self->in_a > 0.0f) {
        self->in_a += self->bias;
        self->duty[0] = 1.0f;
        self->duty[1] = fabsf(self->in_a) > 1.0f ? 0.0f : 1.0f - fabsf(self->in_a);
    } else if (self->in_a < 0.0f) {
        self->in_a -= self->bias;
        self->duty[0] = fabsf(self->in_a) > 1.0f ? 0.0f : 1.0f - fabsf(self->in_a);
        self->duty[1] = 1.0f;
    } else {
        self->duty[0] = 1.0f;
        self->duty[1] = 1.0f;
    }
    if (self->in_b > 0.0f) {
        self->in_b += self->bias;
        self->duty[2] = 1.0f;
        self->duty[3] = fabsf(self->in_b) > 1.0f ? 0.0f : 1.0f - fabsf(self->in_b);
    } else if (self->in_b < 0.0f) {
        self->in_b -= self->bias;
        self->duty[2] = fabsf(self->in_b) > 1.0f ? 0.0f : 1.0f - fabsf(self->in_b);
        self->duty[3] = 1.0f;
    } else {
        self->duty[2] = 1.0f;
        self->duty[3] = 1.0f;
    }
}
