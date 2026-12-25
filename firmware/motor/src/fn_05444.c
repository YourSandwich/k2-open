/* mot_023 0x5444, HAL slot +0x100. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_flash_halfword_program(uint32_t base, uint32_t offset, uint16_t data)
{
    FLASH_ProgramHalfWord(base + offset, data);
}
