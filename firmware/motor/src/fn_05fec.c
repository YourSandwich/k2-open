/* mot_023 0x5fec, driver method +0x168: the four duties to TIM1 when the drive is enabled, zeros otherwise. GPLv3. */
#include "drv.h"

void drv_apply_duties(Drv *self)
{
    if (self->enabled == 1) {
        self->mcu->set_duties(self->mcu, self->duty[0], self->duty[1], self->duty[2], self->duty[3]);
    } else {
        self->mcu->set_duties(self->mcu, 0, 0, 0, 0);
    }
}
