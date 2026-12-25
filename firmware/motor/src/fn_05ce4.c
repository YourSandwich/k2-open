/* mot_023 0x5ce4, encoder method +0x5c: the angle register pair (0x003, two bytes) into the reply buffer, returned
 * shifted right by one. With simulate set, the angle instead advances by sim_step per call, modulo one turn, snapped
 * to whole counts when it crosses one unless that would move it by less than a tenth of a step. GPLv3. */
#include <math.h>
#include "enc.h"

uint16_t enc_read_angle(Enc *self)
{
    uint16_t tx[4] = {0};
    uint8_t *rx = self->rx;
    float turn, angle, step, next, moved;
    int32_t whole;
    uint16_t v;

    tx[0] = ENC_CMD_READ;
    tx[1] = 0x03;
    if (self->simulate == 0) {
        self->mcu->spi_xfer(tx, rx, 4, ENC_SPI_TIMEOUT);
        v = *(uint16_t *)rx;
        self->fresh = 1;
        return v >> 1;
    }
    turn = self->counts_per_turn;
    step = self->sim_step;
    angle = self->sim_angle;
    next = fmodf(step + angle, turn);
    whole = (int32_t)next;
    moved = whole - (int32_t)angle;
    if (moved != 0) {
        next = whole;
        if (fabsf(next - angle) < fabsf(step * 0.1f)) {
            next += step;
        }
    }
    self->sim_angle = next;
    if (next >= 0) {
    } else {
        next += turn;
    }
    v = next;
    *(uint16_t *)rx = v;
    return v >> 1;
}
