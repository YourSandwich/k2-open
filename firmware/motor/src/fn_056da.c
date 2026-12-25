/* mot_023 0x56da, HAL slot +0x16c: sends rs485_out_len bytes of rs485_out when DMA1 channel 2 is idle, copied after
 * the bytes already in the DMA buffer (from its start when the two would pass 255 bytes). GPLv3. */
#include <string.h>
#include "ch32v30x.h"
#include "mcu.h"

void hal_rs485_send_bin(void)
{
    if (DMA1_Channel2->CNTR == 0 && rs485_out_len == 0) {
        rs485_dma_used = 0;
        rs485_tx_off = 0;
    } else if (DMA1_Channel2->CNTR == 0 && rs485_out_len != 0) {
        if (rs485_dma_used + rs485_out_len > 0xff) {
            rs485_dma_used = 0;
        }
        rs485_tx_off = rs485_dma_used;
        memcpy(rs485_tx_dma + rs485_tx_off, rs485_out, rs485_out_len);
        rs485_dma_used = rs485_tx_off + rs485_out_len;
        DMA_Cmd(DMA1_Channel2, DISABLE);
        DMA1_Channel2->MADDR = (uint32_t)(rs485_tx_dma + rs485_tx_off);
        DMA1_Channel2->CNTR = rs485_out_len;
        DMA_Cmd(DMA1_Channel2, ENABLE);
        rs485_out_len = 0;
    }
}
