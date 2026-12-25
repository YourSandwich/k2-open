/* mot_023 0x9414, Filter +0x24: one sample through the first-order low-pass, y = (1 - alpha) x + alpha y_prev; a
 * disabled filter passes x through. GPLv3. */
#include "ctrl.h"

float filter_fn(Filter *self, float x)
{
    float y = x;

    if (self->en) {
        self->out_prev = self->out;
        y = (1.0f - self->alpha) * x + self->out * self->alpha;
    }
    self->in = x;
    self->out = y;
    return y;
}
