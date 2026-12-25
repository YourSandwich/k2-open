/* mot_023 0xbeea, sys+0xa6c: the electrical angle from the encoder: the raw count past elec_offset, modulo sys+0x11c,
 * scaled by sys+0x120. GPLv3. */
#include <math.h>
#include "enc.h"
#include "sys.h"

float sys_enc_elec_angle(Sys *self)
{
    return fmodf(self->enc->counts_per_turn + self->enc->raw - self->elec_offset, self->counts_per_elec)
           * self->elec_rad_per_count;
}
