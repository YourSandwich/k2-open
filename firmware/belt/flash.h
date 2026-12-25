/* bet0_000_001's calibration page access (stock 0x29b4-0x2a86). Names are ours: stock is stripped. GPLv3. */
#ifndef __FLASH_H
#define __FLASH_H

#include "ch32v00x.h"

uint8_t Flash_Write(uint32_t addr, uint8_t *buf, uint8_t len);
void Flash_Read(uint32_t addr, uint8_t *buf, uint8_t len);

#endif
