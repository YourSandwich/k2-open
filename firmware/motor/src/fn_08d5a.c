/* mot_023 0x8d5a, Svpwm +0x84: scales (in_a, in_b) down to length 1/sqrt(2) when longer. GPLv3. */
#include "fastmath.h"
#include "svpwm.h"

void svpwm_limit(Svpwm *self)
{
    float m = sqrt_fast(self->in_a * self->in_a + self->in_b * self->in_b);

    if (m > 0.70710677f) {
        self->in_a = self->in_a * 0.70710677f / m;
        self->in_b = self->in_b * 0.70710677f / m;
    }
}
