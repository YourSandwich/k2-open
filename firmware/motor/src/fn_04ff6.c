/* mot_023 0x4ff6, HAL slot +0x158. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_iwdg_feed(void)
{
    IWDG_ReloadCounter();
}
