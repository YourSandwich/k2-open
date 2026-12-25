/* mot_023 0x99d0, Pid +0xc4: one step of the PID on fal(ref - fdb): P, I with back-calculation anti-windup (kc) and
 * clamped to i_max, D through d_filter, the sum clamped to out_max. run 1 steps, run 0 holds out, any other run
 * becomes 1 and holds out once. GPLv3. */
#include "ctrl.h"

float pid_step(Pid *self)
{
    float u;

    if (!self->en) {
        self->out = 0.0f;
        return 0.0f;
    }
    if (self->bypass) {
        self->out = self->ref;
        return self->out;
    }
    if (self->run == 1) {
        self->e = self->ref - self->fdb;
        self->e = self->fal.eval(&self->fal, self->e);
        self->p = self->kp_w * self->e;
        self->i = self->i_state - self->aw + self->ts * self->ki_w * self->e;
        self->d = (self->e - self->e_prev) / self->ts * self->kd_w;
        self->d = self->d_filter.fn(&self->d_filter, self->d);
        self->i = limitf(self->i, self->i_max);
        u = self->d + self->p + self->i;
        self->u = u;
        self->out = limitf(u, self->out_max);
        self->i_state = self->i;
        self->e_prev = self->e;
        self->aw = self->kc * (u - self->out);
    } else if (self->run != 0) {
        self->run = 1;
    }
    return self->out;
}
