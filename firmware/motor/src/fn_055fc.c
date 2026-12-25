/* mot_023 0x55fc, HAL slot +0x64. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

uint8_t hal_exti8_pending(void)
{
    return EXTI_GetITStatus(EXTI_Line8);
}
