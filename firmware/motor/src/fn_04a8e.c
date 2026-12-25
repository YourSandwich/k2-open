/* mot_023 0x4a8e, HAL slot +0x144. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_dma_tx_start(uint32_t addr, uint32_t len)
{
    DMA_Cmd(DMA1_Channel2, DISABLE);
    DMA1_Channel2->MADDR = addr;
    DMA1_Channel2->CNTR = len;
    DMA_Cmd(DMA1_Channel2, ENABLE);
}
