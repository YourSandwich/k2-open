/* cfs6's table for call_diff: the CFS-Pro main board's app image (1.1.8.0, cfs6_100_G31-cfs6_236_000.bin), RAM to
 * past the initial stack top 0x20008c20, and the peripheral windows; functions and specs come from -t row files. */
#include "call_diff.h"

static const struct window periph[] = {
    {0x1ffff000, 0x1000},  /* FMC_SIZE (0x1ffff7e0) and the option bytes (0x1ffff800) the FMC functions read */
    {0x40000000, 0x30000}, /* APB1, APB2 and AHB: timers, USART, SPI, CAN, DMA, GPIO, EXTI, AFIO, RCU, FMC */
    {0xe000e000, 0x1000},  /* the system control space: SysTick, NVIC, SCB, CPACR */
};

const struct cboard cboard = {
    "cfs6", 0x08004000, 125884, 0x08100000, {0x20000000, 0xa000}, 0x20009000, periph, 3, 2000,
};
