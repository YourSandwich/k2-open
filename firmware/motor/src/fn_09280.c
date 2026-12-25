/* mot_023 0x9280, Biquad +0x4c: clears the section's history. GPLv3. */
#include "ctrl.h"

void biquad_reset(Biquad *self)
{
    self->x0 = 0.0f;
    self->y0 = 0.0f;
    self->x1 = 0.0f;
    self->x2 = 0.0f;
    self->y1 = 0.0f;
    self->y2 = 0.0f;
}
