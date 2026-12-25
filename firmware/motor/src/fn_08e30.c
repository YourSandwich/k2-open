/* mot_023 0x8e30 (installed by 0x8ebe): with en, |x / scale| through the segment whose upper breakpoint first
 * reaches it, back to x's scale and sign (0 for 0, and y for NaN: stock tests x <= 0 first); without, x itself.
 * Kept in out and returned. GPLv3. */
#include <math.h>
#include "pwl.h"

float pwl_eval(Pwl *self, float x)
{
    float v, y, b;
    int n;
    uint16_t i;

    if (self->en == 0) {
        self->out = x;
        return x;
    }
    v = fabsf(x / self->scale);
    n = self->n - 1;
    for (i = 0; i < n; i++) {
        if (v <= self->x_tab[i + 1]) {
            break;
        }
    }
    b = self->b_tab[i];
    y = (v * self->k_tab[i] + b) * self->scale;
    if (!(x <= 0.0f)) {
        self->out = y;
    } else if (x < 0.0f) {
        self->out = -y;
    } else {
        self->out = 0.0f;
    }
    return self->out;
}
