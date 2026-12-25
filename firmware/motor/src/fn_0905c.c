/* mot_023 0x905c, Fhan +0x50: Han's fhan(x1, x2, r, h), kept in out and returned; 0 when not enabled. GPLv3. */
#include <math.h>
#include "fastmath.h"
#include "fhan.h"

float fhan_step(Fhan *self)
{
    float ay;
    float half;
    float fh = 0.0f;

    if (self->en) {
        self->y = self->x1 + self->h * self->x2;
        ay = fabsf(self->y);
        self->a0 = sqrt_fast(self->d2 + self->r8 * ay);
        if (ay > self->d0) {
            half = (self->a0 - self->d) * 0.5f;
            /* Stock's build turned sign(y) * half and -r * sign(a) into these branches; a zero adds or gives +0. */
            if (!(self->y <= 0.0f)) {
                self->a = self->x2 + half;
            } else if (self->y < 0.0f) {
                self->a = self->x2 - half;
            } else {
                self->a = self->x2;
            }
        } else {
            self->a = self->y / self->h + self->x2;
        }
        if (fabsf(self->a) > self->d) {
            if (!(self->a <= 0.0f)) {
                fh = -self->r;
            } else if (self->a < 0.0f) {
                fh = self->r;
            }
        } else {
            fh = self->a * self->k;
        }
    }
    self->out = fh;
    return fh;
}
