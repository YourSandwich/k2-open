/* bet0_000_001's CS1237 strain ADC on PC5 (SCLK) and PC6 (DOUT) (stock 0x2716-0x29b4). Names are ours. GPLv3. */
#ifndef __CS1237_H
#define __CS1237_H

#include "ch32v00x.h"

void CS1237_DoutInput(void);
void CS1237_DoutOutput(void);
void CS1237_Delay(void);
uint8_t CS1237_ReadConfig(void);
uint32_t CS1237_ReadData(void);
uint8_t CS1237_Config(void);
void CS1237_Init(void);
void CS1237_Poll(void);

#endif
