/* bet0_000_001's USART1 on PC0/PC1, 230400 Bd, with its 8-slot receive queue (stock 0x2dca-0x2fe4). Names are
 * ours: stock is stripped. GPLv3. */
#ifndef __USART_H
#define __USART_H

#include "ch32v00x.h"

extern uint16_t USART1_IdleCnt;
extern uint16_t USART1_SendTimer;

void USART1_Init(void);
uint8_t USART1_Send(uint8_t *buf, uint8_t n, uint16_t timeout);
uint8_t USART1_Judge(void);
void USART1_Process(void);

#endif
