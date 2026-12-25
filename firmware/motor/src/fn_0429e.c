/* mot_023 0x429e, HAL slot +0x6c. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

uint16_t hal_gpio_mode(uint16_t v)
{
    switch (v) {
    case 2:
        return 4;
    case 3:
        return 40;
    case 4:
        return 72;
    case 5:
        return 20;
    case 6:
        return 16;
    case 7:
        return 28;
    case 8:
        return 24;
    default:
        return 0;
    }
}
