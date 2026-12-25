/* mot_023 0x5464, HAL slot +0x108. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_flash_block_erase(uint32_t base, uint32_t kb)
{
    FLASH_EraseBlock_32K_Fast(base + (kb << 10));
}
