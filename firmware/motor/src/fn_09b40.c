/* mot_023 0x9b40, Td +0x98: one step: Fhan on the error x1 - in, Euler on x1 and x2, outputs from the previous state
 * (out_v and out_a scaled by kv and ka); a disabled Td passes in through. Returns 0.0f. GPLv3. */
#include "ctrl.h"

float td_step(Td *self)
{
    float fh;

    if (!self->en) {
        self->out_x1 = self->in;
        self->out_v = 0.0f;
        self->out_a = 0.0f;
        return 0.0f;
    }
    self->x1_prev = self->x1;
    self->x2_prev = self->x2;
    self->fhan.x2 = self->x2;
    self->fhan.x1 = self->x1 - self->in;
    if (self->wrap) {
        if (self->fhan.x1 > 3.14159265f) {
            self->fhan.x1 -= 6.2831855f;
        } else if (self->fhan.x1 < -3.14159265f) {
            self->fhan.x1 += 6.2831855f;
        }
    }
    fh = self->fhan.step(&self->fhan);
    self->fh = fh;
    self->x2 = self->x2_prev + fh * self->ts;
    self->x1 = self->x1_prev + self->ts * self->x2_prev;
    if (self->wrap) {
        if (self->x1 >= 6.2831855f) {
            self->x1 -= 6.2831855f;
        } else if (self->x1 < 0.0f) {
            self->x1 += 6.2831855f;
        }
    }
    self->out_x1 = self->x1_prev;
    self->out_v = self->kv * self->x2_prev;
    self->out_a = self->ka * fh;
    return 0.0f;
}
