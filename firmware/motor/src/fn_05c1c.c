/* mot_023 0x5c1c, encoder method +0x44: reads the encoder's register 0x113, one byte. GPLv3. */
#include "enc.h"

uint8_t enc_read_113(Enc *self)
{
    uint8_t rx[3] = {0};
    uint16_t tx[3] = {ENC_CMD_READ | (0x113 >> 8), 0x113 & 0xff, 0};

    self->mcu->spi_xfer(tx, rx, 3, ENC_SPI_TIMEOUT);
    return rx[0];
}
