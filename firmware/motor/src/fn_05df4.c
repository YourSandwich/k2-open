/* mot_023 0x5df4: the encoder object's set-up: its methods, a fresh 4-byte reply buffer, one raw read and the
 * direction applied twice (so raw and raw_last both hold it). Returns 1. GPLv3. */
#include <stdlib.h>
#include "enc.h"

uint8_t enc_init(Enc *self)
{
    self->unwrap = enc_unwrap;
    self->update = enc_update;
    self->read_angle = enc_read_angle;
    self->direction = enc_direction;
    self->read_113 = enc_read_113;
    self->write_reg = enc_write_reg;
    self->read_reg = enc_read_reg;
    self->read_raw = enc_read_raw;
    self->cmd_c0 = enc_cmd_c0;
    if (self->rx) {
        free(self->rx);
    }
    self->rx = malloc(4);
    self->read_raw(self);
    self->direction(self);
    self->direction(self);
    return 1;
}
