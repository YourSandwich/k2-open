/* mot_023 0xbd76, sys+0xa7c: whether the stored calibration is usable: phase_order_invert 0 or 1, |elec_offset| below
 * two turns per pole pair in counts, and elec_offset_err_deg below 360. GPLv3. */
#include <math.h>
#include "ctrl.h"
#include "enc.h"
#include "sys.h"

uint8_t sys_calib_valid(Sys *self)
{
    if (self->phase_order_invert != 0 && self->phase_order_invert != 1) {
        return 0;
    }
    if (fabsf(self->elec_offset) >= (float)(self->enc->counts_per_turn * 2 / self->motor->pole_pairs)) {
        return 0;
    }
    return self->elec_offset_err_deg < 360.0f;
}
