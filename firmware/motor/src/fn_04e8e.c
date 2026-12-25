/* mot_023 0x4e8e, HAL slot +0xa8. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_flash_clock(Mcu *self)
{
    (void)self;
    FLASH_Access_Clock_Cfg(0);
}
