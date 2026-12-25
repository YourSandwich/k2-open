/* bet0_000_001's USART1 (stock 0x2dca-0x2fe4): bytes into a 32-byte buffer, a burst judged after 60 idle ticks
 * into an 8-slot queue, the main loop's dispatch, and the reply sender. Names are ours: stock is stripped. GPLv3. */
#include <string.h>

#include "belt_mdl.h"
#include "usart.h"

void USART1_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));

uint8_t USART1_FrameLen[8];
uint16_t USART1_IdleCnt;
uint8_t USART1_Queue[8][32];
uint8_t USART1_RxBuf[32];
uint8_t USART1_RxIdx;
uint16_t USART1_SendTimer;
uint8_t USART1_SlotRd;
uint8_t USART1_SlotWr;

void USART1_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure = {0};
    USART_InitTypeDef USART_InitStructure = {0};
    NVIC_InitTypeDef NVIC_InitStructure = {0};

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOC | RCC_APB2Periph_USART1 | RCC_APB2Periph_AFIO, ENABLE);
    GPIO_PinRemapConfig(GPIO_FullRemap_USART1, ENABLE);
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_0;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;
    GPIO_Init(GPIOC, &GPIO_InitStructure);
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_1;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOC, &GPIO_InitStructure);
    USART_InitStructure.USART_BaudRate = 230400;
    USART_InitStructure.USART_WordLength = USART_WordLength_8b;
    USART_InitStructure.USART_StopBits = USART_StopBits_1;
    USART_InitStructure.USART_Parity = USART_Parity_No;
    USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    USART_InitStructure.USART_Mode = USART_Mode_Tx | USART_Mode_Rx;
    USART_Init(USART1, &USART_InitStructure);
    USART_ITConfig(USART1, USART_IT_RXNE, ENABLE);
    NVIC_InitStructure.NVIC_IRQChannel = USART1_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStructure);
    USART_Cmd(USART1, ENABLE);
}

/* Indexing buf beside the count gives stock's register use (belt_firmware.md). */
uint8_t USART1_Send(uint8_t *buf, uint8_t n, uint16_t timeout)
{
    uint8_t i = 0;

    if (n > 32)
        return 0;
    USART1_SendTimer = 1;
    while (n) {
        while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET) {
            if (USART1_SendTimer > timeout)
                break;
        }
        USART_SendData(USART1, buf[i]);
        i++;
        n--;
    }
    return 1;
}

uint8_t USART1_Judge(void)
{
    if (USART1_RxBuf[0] == Proto_Hdr.head && USART1_RxBuf[1] == Proto_Hdr.addr) {
        memcpy(USART1_Queue[USART1_SlotWr], USART1_RxBuf, USART1_RxIdx);
        USART1_FrameLen[USART1_SlotWr] = USART1_RxIdx;
        USART1_SlotWr++;
        if (USART1_SlotWr > 7)
            USART1_SlotWr = 0;
    }
    memset(USART1_RxBuf, 0, USART1_RxIdx);
    USART1_RxIdx = 0;
    return 1;
}

void USART1_Process(void)
{
    if (USART1_SlotRd != USART1_SlotWr) {
        Proto_Dispatch(USART1_Queue[USART1_SlotRd], USART1_FrameLen[USART1_SlotRd]);
        USART1_SlotRd++;
        if (USART1_SlotRd > 7)
            USART1_SlotRd = 0;
    }
}

void USART1_IRQHandler(void)
{
    if (USART_GetITStatus(USART1, USART_IT_RXNE) != RESET) {
        USART1_RxBuf[USART1_RxIdx++] = USART_ReceiveData(USART1);
        USART1_IdleCnt = 1;
    }
}
