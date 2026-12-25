/* mot_023 0x9aa4, Pid +0xc8: clears e_prev, the integral state and out. GPLv3. */
#include "ctrl.h"

void pid_reset(Pid *self)
{
    self->e_prev = 0.0f;
    self->i_state = 0.0f;
    self->out = 0.0f;
}
