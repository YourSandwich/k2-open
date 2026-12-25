/* mot_023 0x5c50, encoder method +0x48: writes n (up to 4) bytes from register reg on. Returns 1. GPLv3. */
#include "enc.h"

uint8_t enc_write_reg(Enc *self, uint16_t reg, uint8_t *data, uint8_t n)
{
    uint16_t tx[6] = {0};
    uint8_t rx[6] = {0};
    uint8_t i;

    tx[0] = ENC_CMD_WRITE | (reg >> 8);
    tx[1] = reg & 0xff;
    for (i = 0; i != n; i++) {
        tx[2 + i] = data[i];
    }
    self->mcu->spi_xfer(tx, rx, n + 2, ENC_SPI_TIMEOUT);
    return 1;
}
