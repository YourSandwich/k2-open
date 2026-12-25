/* mot_023 0x918e, Fwc +0x40: field weakening. Above the base speed id = (wm_base - |w|) phi_e / (|w| Ld), clamped to
 * [-I_max, 0], and iq is limited to sqrt(I_max^2 - id^2). GPLv3. */
#include <math.h>
#include "ctrl.h"
#include "fastmath.h"
#include "rvops.h"

float fwc_step(Fwc *self)
{
    float w_abs, id, lim;

    if (self->en) {
        self->spd = *self->spd_p;
        w_abs = fabsf(self->spd);
        if (!(w_abs <= self->wm_base)) {
            id = (self->wm_base - w_abs) * self->phi_e / (w_abs * self->Ld);
            if (id < -self->I_max) {
                id = -self->I_max;
            } else {
                id = fmin_s(id, 0.0f);
            }
            self->id_out = id;
            lim = sqrt_fast(self->I_max * self->I_max - id * id);
            self->iq_max = lim;
            if (self->iq_in < -lim) {
                self->iq_out = -lim;
            } else {
                self->iq_out = fmin_s(lim, self->iq_in);
            }
            return 0.0f;
        }
    }
    self->id_out = 0.0f;
    self->iq_out = self->iq_in;
    return 0.0f;
}
