/* mot_023 0x3986, HAL slot +0x8c: sets up every mapped pin that has a mode, through the gpio_init slot; stock's code
 * is the loop fully unrolled. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_gpio_init_all(Mcu *self)
{
    PinMap *map = self->pins;
    uint16_t i;

#pragma GCC unroll 80
    for (i = 0; i < 80; i++) {
        if (map->pin[i] && map->pin[i]->mode) {
            self->gpio_init(self, map->pin[i]->num, map->pin[i]->mode);
        }
    }
}
