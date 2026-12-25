/* mot_023 0x5002, HAL slot +0x15c. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_wwdg_feed(void)
{
    WWDG_SetCounter(0x7f);
}
