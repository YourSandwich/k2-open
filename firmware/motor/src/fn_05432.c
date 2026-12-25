/* mot_023 0x5432, HAL slot +0xfc. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_flash_page_program(uint32_t base, uint32_t page, uint32_t *data)
{
    FLASH_ProgramPage_Fast(base + (page << 8), data);
}
