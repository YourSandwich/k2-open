/* bet0_000_001's RS485 protocol: the frame header, the five functions and their replies (stock 0x2372-0x2710).
 * Names are ours: stock is stripped. GPLv3. */
#ifndef __BELT_MDL_H
#define __BELT_MDL_H

#include "ch32v00x.h"

typedef struct {
    uint8_t head;
    uint8_t addr;
    uint8_t len;
    uint8_t state;
    uint8_t func;
    uint8_t *data;
    uint8_t crc;
} Proto_HeaderTypeDef;

extern Proto_HeaderTypeDef Proto_Hdr;
extern uint32_t Proto_Sample;

void Proto_SwapCopy32(uint8_t *src, uint8_t *dst);
uint8_t Proto_Crc8(uint8_t *p, uint8_t len);
void Proto_AddrPinInit(void);
void Proto_Init(void);
void Proto_SendReply(uint8_t *payload, uint8_t n);
uint8_t *Proto_VersionReply(void);
void Proto_GetVersion(uint8_t *req);
uint8_t *Proto_ReadFlashReply(void);
void Proto_ReadFlash(uint8_t *req);
uint8_t *Proto_WriteFlashReply(void);
void Proto_WriteFlash(uint8_t *req);
uint8_t *Proto_AdcReply(void);
void Proto_GetAdc(uint8_t *req);
uint8_t *Proto_MoveReply(void);
void Proto_SetMove(uint8_t *req);
void Proto_Dispatch(uint8_t *frame, uint8_t len);

#endif
