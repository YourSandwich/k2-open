/* mot_023 0x5338, HAL slot +0x50. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

uint8_t hal_spi_send(uint16_t data)
{
    while (SPI_I2S_GetFlagStatus(SPI1, SPI_I2S_FLAG_TXE) == RESET) {
    }
    SPI_I2S_SendData(SPI1, data);
    return 1;
}
