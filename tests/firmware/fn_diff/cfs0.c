/* cfs0's table for call_diff: the CFS box main board's app image (1.1.8.0, cfs0_050_G32-cfs0_000_153.bin), RAM to
 * past the initial stack top 0x20006ee8, and the peripheral windows; functions and specs come from -t row files. */
#include "call_diff.h"

static const struct window periph[] = {
    {0x1ffff000, 0x1000},  /* FMC_SIZE (0x1ffff7e0) and the option bytes (0x1ffff800) the FMC functions read */
    {0x40000000, 0x30000}, /* APB1, APB2 and AHB: timers, USART, SPI, I2C, GPIO, EXTI, AFIO, RCU, FMC */
    {0xe000e000, 0x1000},  /* the system control space: SysTick, NVIC, SCB, CPACR */
};

const struct cboard cboard = {
    "cfs0", 0x08003000, 175672, 0x08100000, {0x20000000, 0x8000}, 0x20007000, periph, 3, 2000,
};
