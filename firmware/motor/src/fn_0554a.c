/* mot_023 0x554a, HAL slot +0x168: sends the text in rs485_out when DMA1 channel 2 is idle: appended to the DMA
 * buffer (which restarts when the two would pass 255 bytes) and sent from where it starts; rs485_out is emptied.
 * GPLv3. */
#include <string.h>
#include "ch32v30x.h"
#include "mcu.h"

void hal_rs485_send_text(void)
{
    size_t len = strlen(rs485_out);

    if (DMA1_Channel2->CNTR == 0 && len == 0) {
        rs485_tx_dma[0] = 0;
        rs485_tx_off = 0;
    } else if (DMA1_Channel2->CNTR == 0 && len != 0) {
        if (len + strlen(rs485_tx_dma) > 0xff) {
            rs485_tx_dma[0] = 0;
        }
        rs485_tx_off = strlen(rs485_tx_dma);
        strcat(rs485_tx_dma, rs485_out);
        DMA_Cmd(DMA1_Channel2, DISABLE);
        DMA1_Channel2->MADDR = (uint32_t)(rs485_tx_dma + rs485_tx_off);
        DMA1_Channel2->CNTR = len;
        DMA_Cmd(DMA1_Channel2, ENABLE);
        rs485_out[0] = 0;
    }
}
