/* mot_023 0x680a, Enc +0x3c (called by sys_construct): clears the encoder, installs itself and enc_init, 15 bits,
 * 0x8000 counts per turn, direction 1 and a simulation step of -1. GPLv3. */
#include <string.h>
#include "enc.h"

void enc_construct(Enc *self)
{
    memset(self, 0, sizeof(Enc));
    self->construct = enc_construct;
    self->init = enc_init;
    self->dir = 1;
    self->bits = 15;
    self->counts_per_turn = 0x8000;
    self->sim_step = -1.0f;
}
