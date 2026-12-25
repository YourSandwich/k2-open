/* mot_023 0xb758, sys+0x9e0: polls the enable pin: a rise switches the control off, a fall switches it on unless an
 * alarm is set; otherwise, while drv is off, the pulse input follows the position and pulse_angle is refreshed. GPLv3. */
#include "drv.h"
#include "sys.h"

void sys_enable_poll(Sys *self)
{
    uint16_t prev;
    uint16_t level;

    self->pulse.hold_prev = self->pulse.hold;
    level = self->mcu->pin_read(self->drv->io[DRV_IO_EN].num);
    prev = self->pulse.hold_prev;
    self->pulse.hold = level;
    if (prev == 0) {
        if (level == 1) {
            self->control_switch(self, 0);
            return;
        }
    } else if (prev == 1 && level == 0) {
        if (self->protect.alarm == 0) {
            self->control_switch(self, 1);
        }
        return;
    }
    if (self->drv->enabled == 0) {
        self->pulse.set_angle(&self->pulse, self->pos * self->rad_per_count);
        self->pulse_angle = self->motion_dir > 0.0f ? self->pulse.pos * self->pulse.rad_per_count
                                                    : 6.2831855f - self->pulse.pos * self->pulse.rad_per_count;
    }
}
