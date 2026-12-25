/* mot_023 0x5bd0 and 0x5bec, encoder methods +0x58 and +0x60: one position update (read, direction, unwrap), and the
 * raw read with its value modulo one turn. GPLv3. */
#include "enc.h"

int32_t enc_update(Enc *self)
{
    self->read_raw(self);
    self->direction(self);
    self->unwrap(self);
    return self->position;
}

void enc_read_raw(Enc *self)
{
    self->raw_read = self->read_angle(self);
    self->raw_mod = self->raw_read % self->counts_per_turn;
}
