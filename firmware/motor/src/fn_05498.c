/* mot_023 0x5498, HAL slot +0x11c. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_flash_lock(void)
{
    FLASH_Lock();
}
