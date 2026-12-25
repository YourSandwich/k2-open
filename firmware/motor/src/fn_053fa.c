/* mot_023 0x53fa, HAL slot +0x54. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

uint8_t hal_spi_receive(void)
{
    while (SPI_I2S_GetFlagStatus(SPI1, SPI_I2S_FLAG_RXNE) == RESET) {
    }
    return SPI_I2S_ReceiveData(SPI1);
}
