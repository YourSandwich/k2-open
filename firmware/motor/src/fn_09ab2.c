/* mot_023 0x9ab2 (installed by 0x6444, 0x6480, 0x64e8): Pid's init: step and reset, the working gains from the set
 * ones, the state cleared, then d_filter's and fal's inits; returns 1. GPLv3. */
#include "ctrl.h"

uint8_t pid_init(Pid *self)
{
    self->step = pid_step;
    self->reset = pid_reset;
    self->kp_w = self->kp;
    self->ki_w = self->ki;
    self->kd_w = self->kd;
    self->ref = 0.0f;
    self->fdb = 0.0f;
    self->e = 0.0f;
    self->e_prev = 0.0f;
    self->out = 0.0f;
    self->p = 0.0f;
    self->i = 0.0f;
    self->i_state = 0.0f;
    self->u = 0.0f;
    self->aw = 0.0f;
    self->d = 0.0f;
    self->d_filter.init(&self->d_filter);
    self->fal.init(&self->fal);
    return 1;
}
