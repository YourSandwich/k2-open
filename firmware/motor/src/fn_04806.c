/* mot_023 0x4806, HAL slot +0x178. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_hclk_div2(void)
{
    RCC->CFGR0 &= ~(uint32_t)0xf0;
    RCC->CFGR0 |= RCC_SYSCLK_Div2;
}
