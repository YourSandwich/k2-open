/* mot_023 0x5f42, driver method +0x16c: drives the pin at +0x128 high. GPLv3. */
#include "drv.h"

void drv_pin_128_high(Drv *self)
{
    self->mcu->pin_high(self->io[DRV_IO_PIN_128].num);
}
