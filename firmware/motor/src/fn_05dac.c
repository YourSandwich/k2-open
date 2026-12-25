/* mot_023 0x5dac, encoder method +0x4c: reads from register reg on and copies the n + 2 reply bytes (spi_xfer stores
 * them last first) to out. Returns 1. GPLv3. */
#include <string.h>
#include "enc.h"

uint8_t enc_read_reg(Enc *self, uint16_t reg, uint8_t *out, uint8_t n)
{
    uint16_t tx[6] = {0};
    uint8_t rx[6] = {0};

    tx[0] = ENC_CMD_READ | (reg >> 8);
    tx[1] = reg & 0xff;
    self->mcu->spi_xfer(tx, rx, n + 2, ENC_SPI_TIMEOUT);
    memcpy(out, rx, n + 2);
    return 1;
}
