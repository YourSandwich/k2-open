/* mot_023 0x5454, HAL slot +0x104. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_flash_page_erase(uint32_t base, uint32_t page)
{
    FLASH_ErasePage_Fast(base + (page << 8));
}
