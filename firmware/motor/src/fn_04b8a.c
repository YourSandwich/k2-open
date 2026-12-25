/* mot_023 0x4b8a, HAL slot +0x138. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_usart_tx_dma_on(void)
{
    USART_DMACmd(USART3, USART_DMAReq_Tx, ENABLE);
}
