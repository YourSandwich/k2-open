/* mot_023 0xe236, sys+0xa50: samples the DIR pin and sets the step counter's direction; with correction on, a change
 * of level also keeps the step count. GPLv3. */
#include "drv.h"
#include "sys.h"

void sys_dir_sample(Sys *self)
{
    uint16_t level;

    self->pulse.dir_prev = self->pulse.correct_neg;
    level = self->mcu->pin_read(self->drv->io[DRV_IO_DIR].num);
    self->pulse.correct_neg = level;
    if (self->pulse.correct_en != 0 && level != self->pulse.dir_prev) {
        self->pulse.correct_state = 2;
        self->pulse.correct_ref = self->mcu->step_count();
    }
    if (self->pulse.correct_neg != 0) {
        self->pulse.dir = 1;
        self->mcu->step_count_up();
    } else {
        self->pulse.dir = -1;
        self->mcu->step_count_down();
    }
}
