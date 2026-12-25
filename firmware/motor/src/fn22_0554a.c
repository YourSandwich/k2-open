/* mot_022 0x554a, HAL slot +0x164: sends the current one of the two 256-byte buffers by DMA1 channel 2 (its text up
 * to the NUL), then switches rs485_dbuf_idx to the other buffer and empties it. The index is another file's, as
 * stock's gp-relative load at each use shows. GPLv3. */
#include <string.h>
#include "ch32v30x.h"
#include "mcu.h"

void hal_rs485_send_dbuf(void)
{
    char *p;

    DMA_Cmd(DMA1_Channel2, DISABLE);
    p = rs485_dbuf[rs485_dbuf_idx];
    DMA1_Channel2->MADDR = (uint32_t)p;
    DMA1_Channel2->CNTR = strlen(p);
    DMA_Cmd(DMA1_Channel2, ENABLE);
    rs485_dbuf_idx = (rs485_dbuf_idx + 1) & 1;
    rs485_dbuf[rs485_dbuf_idx][0] = 0;
}
