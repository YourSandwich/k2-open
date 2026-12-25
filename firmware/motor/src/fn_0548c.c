/* mot_023 0x548c, HAL slot +0x118. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_flash_unlock(void)
{
    FLASH_Unlock();
}
