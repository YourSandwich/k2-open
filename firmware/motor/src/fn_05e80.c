/* mot_023 0x5e80, driver method +0x164: toggles the LED pin every blink_calls calls. GPLv3. */
#include "drv.h"

void drv_blink(Drv *self)
{
    if (self->blink_count % self->blink_calls == 0) {
        self->mcu->pin_toggle(self->io[DRV_IO_LED].num);
    }
    self->blink_count++;
}
