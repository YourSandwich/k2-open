/* mot_023 0x5522, HAL slot +0x160. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_uart_putc(uint16_t c)
{
    while (USART_GetFlagStatus(USART3, USART_FLAG_TC) == RESET) {
    }
    USART_SendData(USART3, c);
}
