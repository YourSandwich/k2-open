/* mot_023 0x5b80: the encoder's multi-turn position: a raw step of more than half a turn counts a turn the other
 * way; with single_turn set the turns are left out. GPLv3. */
#include "enc.h"

int32_t enc_unwrap(Enc *self)
{
    int32_t half = self->counts_per_turn >> 1;
    int32_t step = self->raw - self->raw_last;

    if (step < -half) {
        self->turns++;
    } else if (step > half) {
        self->turns--;
    }
    self->position = !self->single_turn * self->turns * self->counts_per_turn + self->raw;
    return self->position;
}
