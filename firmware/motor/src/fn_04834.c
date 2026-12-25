/* mot_023 0x4834, HAL slot +0x7c. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_chip_uid(uint32_t *uid)
{
    uid[0] = *(volatile uint32_t *)0x1ffff7e8;
    uid[1] = *(volatile uint32_t *)0x1ffff7ec;
    uid[2] = *(volatile uint32_t *)0x1ffff7f0;
}
