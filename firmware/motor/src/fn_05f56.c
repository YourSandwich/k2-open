/* mot_023 0x5f56, driver method +0x170: drives the pin at +0x128 low; main runs it once per task. GPLv3. */
#include "drv.h"

void drv_pin_128_low(Drv *self)
{
    self->mcu->pin_low(self->io[DRV_IO_PIN_128].num);
}
