/* mot_023 0x5610, HAL slot +0x180. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_exti8_clear(void)
{
    EXTI_ClearITPendingBit(EXTI_Line8);
}
