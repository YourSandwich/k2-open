/* mot_023 0x4ab8, HAL slot +0x98: DMA1 channel 2 sends the RS485 transmit buffer to USART3, channel 3 receives into
 * the 100-byte receive buffer. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_rs485_dma_init(Mcu *self)
{
    DMA_InitTypeDef init = {0};

    (void)self;
    RCC_AHBPeriphClockCmd(RCC_AHBPeriph_DMA1, ENABLE);
    DMA_DeInit(DMA1_Channel2);
    init.DMA_PeripheralBaseAddr = (uint32_t)&USART3->DATAR;
    init.DMA_MemoryBaseAddr = (uint32_t)rs485_tx_dma;
    init.DMA_DIR = DMA_DIR_PeripheralDST;
    init.DMA_BufferSize = sizeof(rs485_tx_dma);
    init.DMA_PeripheralInc = DMA_PeripheralInc_Disable;
    init.DMA_MemoryInc = DMA_MemoryInc_Enable;
    init.DMA_PeripheralDataSize = DMA_PeripheralDataSize_Byte;
    init.DMA_MemoryDataSize = DMA_MemoryDataSize_Byte;
    init.DMA_Mode = DMA_Mode_Normal;
    init.DMA_Priority = DMA_Priority_VeryHigh;
    init.DMA_M2M = DMA_M2M_Disable;
    DMA_Init(DMA1_Channel2, &init);
    DMA_Cmd(DMA1_Channel2, ENABLE);

    DMA_DeInit(DMA1_Channel3);
    init.DMA_PeripheralBaseAddr = (uint32_t)&USART3->DATAR;
    init.DMA_MemoryBaseAddr = (uint32_t)rs485_rx;
    init.DMA_DIR = DMA_DIR_PeripheralSRC;
    init.DMA_BufferSize = sizeof(rs485_rx);
    init.DMA_PeripheralInc = DMA_PeripheralInc_Disable;
    init.DMA_MemoryInc = DMA_MemoryInc_Enable;
    init.DMA_PeripheralDataSize = DMA_PeripheralDataSize_Byte;
    init.DMA_MemoryDataSize = DMA_MemoryDataSize_Byte;
    init.DMA_Mode = DMA_Mode_Normal;
    init.DMA_Priority = DMA_Priority_VeryHigh;
    init.DMA_M2M = DMA_M2M_Disable;
    DMA_Init(DMA1_Channel3, &init);
    DMA_Cmd(DMA1_Channel3, ENABLE);
    USART_DMACmd(USART3, USART_DMAReq_Tx, ENABLE);
    USART_DMACmd(USART3, USART_DMAReq_Rx, ENABLE);
}
