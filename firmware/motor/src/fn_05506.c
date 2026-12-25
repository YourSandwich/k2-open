/* mot_023 0x5506, HAL slot +0x150. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_iwdg_enable(uint16_t ignored)
{
    IWDG_Enable();
}
