/* mot_023 0x94e8, Notch +0x50: clears the section's history. GPLv3. */
#include "ctrl.h"

void notch_reset(Notch *self)
{
    self->x0 = 0.0f;
    self->y1 = 0.0f;
    self->x1 = 0.0f;
    self->y2 = 0.0f;
    self->x2 = 0.0f;
    self->y0 = 0.0f;
}
