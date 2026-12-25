/* mot_023 0x5c04, encoder method +0x64: the last raw value kept, the new one counted in the configured direction and
 * returned. GPLv3. */
#include "enc.h"

int32_t enc_direction(Enc *self)
{
    int32_t v;

    self->raw_last = self->raw;
    v = self->raw_mod;
    if (self->dir < 0) {
        v = self->counts_per_turn - v;
    }
    self->raw = v;
    return v;
}
