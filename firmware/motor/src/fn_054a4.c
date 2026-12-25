/* mot_023 0x54a4, HAL slot +0x120. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_flash_clear_flags(void)
{
    FLASH_ClearFlag(FLASH_FLAG_BSY | FLASH_FLAG_EOP | FLASH_FLAG_WRPRTERR);
}
