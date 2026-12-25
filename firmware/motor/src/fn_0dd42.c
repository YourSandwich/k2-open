/* mot_023 0xdd42, sys+0xa44: sends comm's reply as one 485 frame (notes/protocol/msgblock_485.md): head, address,
 * length, state (bit 0 stalled, 1 alarm, 2 error), the command, comm.len data bytes, CRC-8 from len on. GPLv3. */
#include "mcu.h"
#include "out.h"
#include "sys.h"

uint8_t crc8(const uint8_t *data, uint32_t len);

void sys_reply_send(Sys *self)
{
    const uint8_t *from_len;
    int8_t state;

    out_putc(0xf7);
    out_putc(self->bus_addr);
    from_len = (const uint8_t *)&rs485_out[rs485_out_len];
    out_putc(self->comm.len + 3);
    state = self->stalled != 0;
    if (self->protect.alarm != 0) {
        state |= 2;
    }
    if (self->protect.err != 0) {
        state |= 4;
    }
    out_putc(state);
    out_putc(self->comm.func);
    out_write2(self->comm.buf, self->comm.len);
    self->comm.crc_tx = crc8(from_len, self->comm.len + 3);
    out_putc(self->comm.crc_tx);
    self->comm.len = 0;
}
