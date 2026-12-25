/* mot_023 0x9440, Filter +0x28: clears out_prev only; out keeps its value. GPLv3. */
#include "ctrl.h"

void filter_reset(Filter *self)
{
    self->out_prev = 0.0f;
}
