/* mot_023 0x535a, HAL slot +0x4c: the encoder's angle registers over SPI1 (commands 0x83 and 0x84, a dummy byte
 * each), PA4 as chip select. Chip select is raised only inside the wait for BSY, as in stock. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_encoder_read(Mcu *self, uint8_t *rx)
{
    uint8_t tx[4] = {0};
    uint8_t got = 0, sent = 0;

    (void)self;
    tx[0] = 0x83;
    tx[2] = 0x84;
    GPIOA->BCR = GPIO_Pin_4;
    while (sent < 4) {
        if (SPI_I2S_GetFlagStatus(SPI1, SPI_I2S_FLAG_TXE) != RESET) {
            SPI_I2S_SendData(SPI1, tx[sent]);
            sent++;
        }
        if (got < 4 && SPI_I2S_GetFlagStatus(SPI1, SPI_I2S_FLAG_RXNE) != RESET) {
            rx[got++] = SPI_I2S_ReceiveData(SPI1);
        }
    }
    while (SPI_I2S_GetFlagStatus(SPI1, SPI_I2S_FLAG_BSY) != RESET) {
        GPIOA->BSHR = GPIO_Pin_4;
    }
}
