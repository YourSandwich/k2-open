/* mot_023 0x44ae, HAL slot +0x140: writes each pin's number (port * 16 + bit, PA0 = 0 .. PE15 = 79) into the
 * variable the pin map points at, skipping unmapped pins; stock's code is the loop fully unrolled. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_pin_map_init(Mcu *self)
{
    PinMap *map = self->pins;
    uint16_t i;

#pragma GCC unroll 80
    for (i = 0; i < 80; i++) {
        if (map->pin[i]) {
            map->pin[i]->num = i;
        }
    }
}
