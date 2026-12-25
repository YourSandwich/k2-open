/* mot_023 0x5512, HAL slot +0x154. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_wwdg_enable(void)
{
    WWDG_Enable(0x7f);
}
