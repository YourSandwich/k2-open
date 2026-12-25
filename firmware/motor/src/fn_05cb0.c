/* mot_023 0x5cb0, encoder method +0x50: sends command byte 0xc0 and two zero bytes; returns the first reply byte.
 * GPLv3. */
#include "enc.h"

uint8_t enc_cmd_c0(Enc *self)
{
    uint8_t rx[3] = {0};
    uint16_t tx[3] = {0};

    tx[0] = 0xc0;
    self->mcu->spi_xfer(tx, rx, 3, ENC_SPI_TIMEOUT);
    return rx[0];
}
