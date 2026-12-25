/* CFS board reference: the Cortex-M4 core registers the GD32 library part uses (SCB, SysTick control, the NVIC's
 * enable, clear-enable and priority arrays), from the image (notes/boards/cfs0_153.md). GPLv3. */
#ifndef CORE_H
#define CORE_H

#include <stdint.h>

#define SCB_VTOR REG32(0xE000ED08U)
#define SCB_AIRCR REG32(0xE000ED0CU)
#define SCB_SCR REG32(0xE000ED10U)
#define SYSTICK_CTRL REG32(0xE000E010U)
#define SYSTICK_CLKSOURCE_HCLK BIT(2)
#define NVIC_VECTTAB_OFFSET_MASK 0x1FFFFF80U
#define SCB_CPACR REG32(0xE000ED88U)
#define SCB_CPACR_CP10_CP11_FULL (0xFU << 20)
#define NVIC_AIRCR_VECTKEY 0x05FA0000U
#define NVIC_ISER_BASE 0xE000E100U
#define NVIC_ICER_BASE 0xE000E180U
#define NVIC_IP_BASE 0xE000E400U

#endif
