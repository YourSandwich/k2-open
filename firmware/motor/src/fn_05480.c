/* mot_023 0x5480, HAL slot +0x114. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_flash_fast_lock(void)
{
    FLASH_Lock_Fast();
}
