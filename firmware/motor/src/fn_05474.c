/* mot_023 0x5474, HAL slot +0x110. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_flash_fast_unlock(void)
{
    FLASH_Unlock_Fast();
}
