/* mot_023 0x94a0, Notch +0x4c: one sample through the section (direct form I, a1 and a2 stored negated); a disabled
 * section passes x through. GPLv3. */
#include "ctrl.h"

float notch_fn(Notch *self, float x)
{
    float y = x;

    if (self->en) {
        y = self->b0 * x + self->b1 * self->x0 + self->b2 * self->x1 + self->a1 * self->y0 + self->a2 * self->y1;
        self->x2 = self->x1;
        self->x1 = self->x0;
        self->y2 = self->y1;
        self->y1 = self->y0;
    }
    self->x0 = x;
    self->y0 = y;
    return y;
}
