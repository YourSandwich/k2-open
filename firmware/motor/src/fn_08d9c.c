/* mot_023 0x8d9c: Svpwm's init: the limit, the modulation by mode (0 none, 1 space vector, 2 none; others become 1),
 * the direct method by direct_mode (0, 1 inverted, 2 ratio, 3 keeps it; others become 1) and the bias. GPLv3. */
#include "svpwm.h"

void svpwm_init(Svpwm *self)
{
    self->limit = svpwm_limit;
    switch (self->mode) {
    case 0:
        self->modulate = svpwm_nop;
        break;
    case 1:
        self->modulate = svpwm_update;
        break;
    case 2:
        self->modulate = svpwm_nop2;
        break;
    default:
        self->mode = 1;
        self->modulate = svpwm_update;
        break;
    }
    switch (self->direct_mode) {
    case 0:
        self->direct = svpwm_direct;
        break;
    case 1:
        self->direct = svpwm_direct_inv;
        break;
    case 2:
        self->direct = svpwm_direct_ratio;
        break;
    case 3:
        break;
    default:
        self->direct_mode = 1;
        self->direct = svpwm_direct_inv;
        break;
    }
    self->bias = self->bias_en ? self->bias_cfg : 0.0f;
}
