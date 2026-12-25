/* bet0_000_001's slider motor: STEP PD2, enable PD4, DIR PC7 (stock 0x2ade-0x2b94). Names are ours. GPLv3. */
#ifndef __MOTOR_H
#define __MOTOR_H

#include "ch32v00x.h"

extern uint32_t Motor_Steps;

void Motor_Init(void);
void Motor_Move(uint8_t dir, uint32_t distance);

#endif
