/* mot_023 0x47f4, HAL slot +0x174. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_hclk_div1(void)
{
    RCC->CFGR0 &= ~(uint32_t)0xf0;
    RCC->CFGR0 |= RCC_SYSCLK_Div1;
}
