/* mot_023 0x5620, HAL slot +0x48. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

uint8_t hal_spi_write(uint8_t reg, uint8_t *data, uint16_t len)
{
    uint8_t i;

    while (SPI_I2S_GetFlagStatus(SPI1, SPI_I2S_FLAG_TXE) == RESET) {
    }
    SPI_I2S_SendData(SPI1, reg & 0x7f);
    for (i = 0; i < len; i++) {
        while (SPI_I2S_GetFlagStatus(SPI1, SPI_I2S_FLAG_TXE) == RESET) {
        }
        SPI_I2S_SendData(SPI1, data[i]);
    }
    return i;
}
