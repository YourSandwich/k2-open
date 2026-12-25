/* mot_023 0x54de, HAL slot +0x13c. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_periph_reset(void)
{
    RCC_APB1PeriphResetCmd(0xffffffff, ENABLE);
    RCC_APB2PeriphResetCmd(0xffffffff, ENABLE);
    RCC_APB1PeriphResetCmd(0xffffffff, DISABLE);
    RCC_APB2PeriphResetCmd(0xffffffff, DISABLE);
}
