/* bet0_000_001's RS485 protocol (stock 0x2372-0x2710): frames F7 ADDR LEN STATE FUNC DATA CRC, functions 0, 2, 4,
 * 6 and 8 (notes/belt_mdl_firmware.md, "Functions"). Names are ours: stock is stripped. GPLv3. */
#include <string.h>

#include "belt_mdl.h"
#include "flash.h"
#include "motor.h"
#include "usart.h"

#define PROTO_PAGE 0x08003C00

typedef struct {
    uint16_t hw_version;
    uint16_t sw_version;
    uint8_t dir;
    uint32_t distance;
    uint32_t page[3];
} Proto_InfoTypeDef;

uint8_t Ack_GetAdc[5];
uint8_t Ack_GetFlash[14];
uint8_t Ack_GetVersion[5];
uint8_t Ack_SetMove[6];
uint8_t Ack_WriteFlash[14];
Proto_HeaderTypeDef Proto_Hdr;
Proto_InfoTypeDef Proto_Info;
uint32_t Proto_Sample;
uint8_t Proto_SlotCopy[32];
uint8_t Proto_TxBuf[32];

void Proto_SwapCopy32(uint8_t *src, uint8_t *dst)
{
    dst[0] = src[3];
    dst[1] = src[2];
    dst[2] = src[1];
    dst[3] = src[0];
}

uint8_t Proto_Crc8(uint8_t *p, uint8_t len)
{
    uint8_t crc = 0;
    uint8_t i, j;

    for (i = 0; i < len; i++) {
        crc ^= p[i];
        for (j = 0; j < 8; j++) {
            if (crc & 0x80)
                crc = (crc << 1) ^ 0x07;
            else
                crc <<= 1;
        }
    }
    return crc;
}

void Proto_AddrPinInit(void)
{
    GPIO_InitTypeDef GPIO_InitStructure = {0};

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOC, ENABLE);
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_3;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(GPIOC, &GPIO_InitStructure);
    GPIO_WriteBit(GPIOC, GPIO_Pin_3, Bit_SET);
}

void Proto_Init(void)
{
    Proto_Hdr.head = 0xF7;
    Proto_Info.hw_version = 0x0102;
    Proto_Info.sw_version = 0x0304;
    Proto_Hdr.state = 0;
    Proto_AddrPinInit();
    Proto_Hdr.addr = GPIO_ReadInputDataBit(GPIOC, GPIO_Pin_3) ? 0x22 : 0x21;
}

void Proto_SendReply(uint8_t *payload, uint8_t n)
{
    Proto_Hdr.len = n + 2;
    Proto_Hdr.func = payload[0];
    Proto_Hdr.data = payload + 1;
    Proto_TxBuf[0] = Proto_Hdr.head;
    Proto_TxBuf[1] = Proto_Hdr.addr;
    Proto_TxBuf[2] = Proto_Hdr.len;
    Proto_TxBuf[3] = Proto_Hdr.state;
    Proto_TxBuf[4] = Proto_Hdr.func;
    memcpy(&Proto_TxBuf[5], Proto_Hdr.data, Proto_Hdr.len - 3);
    Proto_TxBuf[Proto_Hdr.len + 2] = Proto_Crc8(&Proto_TxBuf[2], Proto_Hdr.len);
    USART1_Send(Proto_TxBuf, n + 5, 100);
}

/* The in-place 16-bit swap and the late copy into sw give stock's instruction order (belt_firmware.md). */
uint8_t *Proto_VersionReply(void)
{
    uint16_t ver;
    uint32_t hw;
    uint32_t sw;

    Ack_GetVersion[0] = 0;
    ver = Proto_Info.sw_version;
    ver = (ver << 8) | (ver >> 8);
    hw = (Proto_Info.hw_version << 8) | (Proto_Info.hw_version >> 8);
    memcpy(&Ack_GetVersion[1], &hw, 2);
    sw = ver;
    memcpy(&Ack_GetVersion[3], &sw, 2);
    return Ack_GetVersion;
}

void Proto_GetVersion(uint8_t *req)
{
    Proto_SendReply(Proto_VersionReply(), 5);
}

/* Three 4-byte copies, not one of 12 bytes: GCC writes them as stock's halfword moves. */
uint8_t *Proto_ReadFlashReply(void)
{
    uint32_t page[3];

    Ack_GetFlash[0] = 2;
    Ack_GetFlash[1] = 3;
    Proto_SwapCopy32((uint8_t *)&Proto_Info.page[0], (uint8_t *)&page[0]);
    Proto_SwapCopy32((uint8_t *)&Proto_Info.page[1], (uint8_t *)&page[1]);
    Proto_SwapCopy32((uint8_t *)&Proto_Info.page[2], (uint8_t *)&page[2]);
    memcpy(&Ack_GetFlash[2], &page[0], 4);
    memcpy(&Ack_GetFlash[6], &page[1], 4);
    memcpy(&Ack_GetFlash[10], &page[2], 4);
    return Ack_GetFlash;
}

void Proto_ReadFlash(uint8_t *req)
{
    Flash_Read(PROTO_PAGE, &req[2], req[1] * 4);
    Proto_SwapCopy32(&req[2], (uint8_t *)&Proto_Info.page[0]);
    Proto_SwapCopy32(&req[6], (uint8_t *)&Proto_Info.page[1]);
    Proto_SwapCopy32(&req[10], (uint8_t *)&Proto_Info.page[2]);
    Proto_SendReply(Proto_ReadFlashReply(), 14);
}

uint8_t *Proto_WriteFlashReply(void)
{
    uint32_t page[3];

    Ack_WriteFlash[0] = 4;
    Ack_WriteFlash[1] = 3;
    Proto_SwapCopy32((uint8_t *)&Proto_Info.page[0], (uint8_t *)&page[0]);
    Proto_SwapCopy32((uint8_t *)&Proto_Info.page[1], (uint8_t *)&page[1]);
    Proto_SwapCopy32((uint8_t *)&Proto_Info.page[2], (uint8_t *)&page[2]);
    memcpy(&Ack_WriteFlash[2], &page[0], 4);
    memcpy(&Ack_WriteFlash[6], &page[1], 4);
    memcpy(&Ack_WriteFlash[10], &page[2], 4);
    return Ack_WriteFlash;
}

void Proto_WriteFlash(uint8_t *req)
{
    uint8_t len = req[1] * 4;

    Flash_Write(PROTO_PAGE, &req[2], len);
    Flash_Read(PROTO_PAGE, &req[2], len);
    Proto_SwapCopy32(&req[2], (uint8_t *)&Proto_Info.page[0]);
    Proto_SwapCopy32(&req[6], (uint8_t *)&Proto_Info.page[1]);
    Proto_SwapCopy32(&req[10], (uint8_t *)&Proto_Info.page[2]);
    Proto_SendReply(Proto_WriteFlashReply(), 14);
}

uint8_t *Proto_AdcReply(void)
{
    uint32_t sample;

    Ack_GetAdc[0] = 6;
    Proto_SwapCopy32((uint8_t *)&Proto_Sample, (uint8_t *)&sample);
    memcpy(&Ack_GetAdc[1], &sample, 4);
    return Ack_GetAdc;
}

void Proto_GetAdc(uint8_t *req)
{
    Proto_SendReply(Proto_AdcReply(), 5);
}

uint8_t *Proto_MoveReply(void)
{
    Ack_SetMove[0] = 8;
    Ack_SetMove[1] = Proto_Info.dir;
    Proto_SwapCopy32((uint8_t *)&Proto_Info.distance, &Ack_SetMove[2]);
    return Ack_SetMove;
}

void Proto_SetMove(uint8_t *req)
{
    Proto_Info.dir = req[1];
    Proto_SwapCopy32(&req[2], (uint8_t *)&Proto_Info.distance);
    Proto_SendReply(Proto_MoveReply(), 6);
    if (Proto_Info.distance > 0 && Proto_Info.distance < 0xFFFF)
        Motor_Move(Proto_Info.dir, Proto_Info.distance);
}

void Proto_Dispatch(uint8_t *frame, uint8_t len)
{
    uint8_t n;

    memcpy(Proto_SlotCopy, frame, len);
    n = frame[2];
    if (frame[n + 2] == Proto_Crc8(&frame[2], n)) {
        switch (frame[4]) {
        case 0:
            Proto_GetVersion(&frame[4]);
            break;
        case 2:
            Proto_ReadFlash(&frame[4]);
            break;
        case 4:
            Proto_WriteFlash(&frame[4]);
            break;
        case 6:
            Proto_GetAdc(&frame[4]);
            break;
        case 8:
            Proto_SetMove(&frame[4]);
            break;
        default:
            break;
        }
    }
}
