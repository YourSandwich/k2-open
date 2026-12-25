/* mot_023 0x8a6e: per phase, a positive input drives the first leg and a negative one the second, each with bias
 * added to its size (written back to the input) and clamped to 1; zero turns both legs off. GPLv3. */
#include <math.h>
#include "svpwm.h"

void svpwm_direct(Svpwm *self)
{
    if (self->in_a > 0.0f) {
        self->duty[1] = 0.0f;
        self->in_a += self->bias;
        self->duty[0] = fminf(fabsf(self->in_a), 1.0f);
    } else if (self->in_a < 0.0f) {
        self->duty[0] = 0.0f;
        self->in_a -= self->bias;
        self->duty[1] = fminf(fabsf(self->in_a), 1.0f);
    } else {
        self->duty[0] = 0.0f;
        self->duty[1] = 0.0f;
    }
    if (self->in_b > 0.0f) {
        self->duty[3] = 0.0f;
        self->in_b += self->bias;
        self->duty[2] = fminf(fabsf(self->in_b), 1.0f);
    } else if (self->in_b < 0.0f) {
        self->duty[2] = 0.0f;
        self->in_b -= self->bias;
        self->duty[3] = fminf(fabsf(self->in_b), 1.0f);
    } else {
        self->duty[2] = 0.0f;
        self->duty[3] = 0.0f;
    }
}
