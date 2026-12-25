/* mot_023 0x43ac, HAL slot +0x44: one SPI1 transfer with PA4 as chip select and interrupts off; the reply bytes are
 * stored last first. Chip select is raised only when the transfer ends within `timeout` polls. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

uint8_t hal_spi_xfer(uint16_t *tx, uint8_t *rx, uint16_t len, uint16_t timeout)
{
    uint8_t got = 0, sent = 0;
    uint16_t wait = 0;

    GPIOA->BCR = GPIO_Pin_4;
    __disable_irq();
    while ((sent < len || got < len) && wait < timeout) {
        if (sent < len && (SPI1->STATR & SPI_I2S_FLAG_TXE)) {
            SPI1->DATAR = tx[sent++];
        }
        if (got < len && (SPI1->STATR & SPI_I2S_FLAG_RXNE)) {
            rx[len - got - 1] = SPI1->DATAR;
            got++;
        }
        wait++;
    }
    __enable_irq();
    if (wait >= timeout) {
        return 0;
    }
    GPIOA->BSHR = GPIO_Pin_4;
    return 1;
}
