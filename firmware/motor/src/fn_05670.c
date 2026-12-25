/* mot_023 0x5670, HAL slot +0x5c. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

uint8_t hal_uart_rx_frame(Mcu *self, uint16_t *len)
{
    uint8_t ok = 0;

    (void)self;
    if (USART_GetFlagStatus(USART3, USART_FLAG_IDLE) != RESET) {
        USART_ReceiveData(USART3);
        DMA_ClearFlag(DMA1_FLAG_TC3);
        DMA_Cmd(DMA1_Channel3, DISABLE);
        *len = 100 - DMA_GetCurrDataCounter(DMA1_Channel3);
        DMA_SetCurrDataCounter(DMA1_Channel3, 100);
        DMA_Cmd(DMA1_Channel3, ENABLE);
        ok = 1;
    }
    return ok;
}
