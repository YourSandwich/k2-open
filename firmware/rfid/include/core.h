/* RFID board reference: the Cortex-M23 core's SysTick, NVIC and reset, as static inline functions so that every file
 * using one carries its own copy, as stock's two __NVIC_SetPriority copies show (0x080043ac, 0x0800442c). The functions
 * are those of Arm's CMSIS header core_cm23.h, Copyright (c) Arm Limited, licensed under the Apache License 2.0
 * (firmware/LICENSE.Apache-2.0), changed here: its macros are written out. The rest is GPLv3. */
#ifndef CORE_H
#define CORE_H

#include <stdint.h>

#define SCB_AIRCR REG32(0xE000ED0CU)
#define SCB_VTOR REG32(0xE000ED08U)
#define SCB_SHPR_BASE 0xE000ED1CU
#define NVIC_ISER_BASE 0xE000E100U
#define NVIC_IPR_BASE 0xE000E400U
#define NVIC_PRIO_BITS 2U
#define NVIC_VECTTAB_OFFSET_MASK 0x1FFFFF80U

typedef struct {
    volatile uint32_t CTRL;
    volatile uint32_t LOAD;
    volatile uint32_t VAL;
} SysTick_Type;

#define SysTick ((SysTick_Type *)0xE000E010UL)

typedef enum {
    SysTick_IRQn = -1,
    TIMER5_IRQn = 17,
    USART0_IRQn = 27,
} IRQn_Type;

static inline void __NVIC_EnableIRQ(IRQn_Type IRQn)
{
    if ((int32_t)(IRQn) >= 0) {
        REG32(NVIC_ISER_BASE + ((((uint32_t)IRQn) >> 5) << 2)) = (uint32_t)(1UL << (((uint32_t)IRQn) & 0x1FUL));
    }
}

/* An interrupt's priority byte sits in the NVIC; an exception's (negative IRQn) in the SCB's SHPR words. */
static inline void __NVIC_SetPriority(IRQn_Type IRQn, uint32_t priority)
{
    if ((int32_t)(IRQn) >= 0) {
        REG32(NVIC_IPR_BASE + (((uint32_t)IRQn) & ~3UL)) =
            ((uint32_t)(REG32(NVIC_IPR_BASE + (((uint32_t)IRQn) & ~3UL)) &
                        ~(0xFFUL << ((((uint32_t)IRQn)) & 0x03UL) * 8UL)) |
             (((priority << (8U - NVIC_PRIO_BITS)) & (uint32_t)0xFFUL) << ((((uint32_t)IRQn)) & 0x03UL) * 8UL));
    } else {
        REG32(SCB_SHPR_BASE + (((((uint32_t)IRQn) & 0x0FUL) - 8UL) & ~3UL)) =
            ((uint32_t)(REG32(SCB_SHPR_BASE + (((((uint32_t)IRQn) & 0x0FUL) - 8UL) & ~3UL)) &
                        ~(0xFFUL << ((((uint32_t)IRQn)) & 0x03UL) * 8UL)) |
             (((priority << (8U - NVIC_PRIO_BITS)) & (uint32_t)0xFFUL) << ((((uint32_t)IRQn)) & 0x03UL) * 8UL));
    }
}

static inline __attribute__((noreturn)) void __NVIC_SystemReset(void)
{
    __builtin_arm_dsb(0xF);
    SCB_AIRCR = 0x05FA0004UL;
    __builtin_arm_dsb(0xF);
    for (;;) {
        __builtin_arm_nop();
    }
}

static inline uint32_t SysTick_Config(uint32_t ticks)
{
    if ((ticks - 1UL) > 0xFFFFFFUL) {
        return 1UL;
    }
    SysTick->LOAD = (uint32_t)(ticks - 1UL);
    __NVIC_SetPriority(SysTick_IRQn, (1UL << NVIC_PRIO_BITS) - 1UL);
    SysTick->VAL = 0UL;
    SysTick->CTRL = 7UL;
    return 0UL;
}

#endif
