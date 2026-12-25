/* mot_023 0xd75c, sys+0xa10: switches the control on (traces cleared, pulse reference seated at the position, drive,
 * FOC, LESO and step counter started) or off (step counter stopped, drive, FOC and LESO off, reference re-seated). GPLv3. */
#include <string.h>
#include "ctrl.h"
#include "drv.h"
#include "sys.h"

void sys_control_switch(Sys *self, uint16_t on)
{
    int i;

    if (on) {
        self->trace_idx = 0;
        for (i = 0; i < 10; i++) {
            memset(&self->trace_pos[i], 0, sizeof self->trace_pos[i]);
            memset(&self->trace_spd[i], 0, sizeof self->trace_spd[i]);
        }
        self->pulse.set_angle(&self->pulse, self->pos * self->rad_per_count);
        self->pulse_angle = self->motion_dir > 0.0f ? self->pulse.pos * self->pulse.rad_per_count
                                                    : 6.2831855f - self->pulse.pos * self->pulse.rad_per_count;
        self->drv->enabled = 1;
        self->ctrl->foc_reset(self->ctrl);
        self->ctrl->leso.reset(&self->ctrl->leso, self->angle_mech, 0.0f, 0.0f);
        self->ctrl->enabled = 1;
        self->ctrl->leso.en = 1;
        self->mcu->step_count_set(0);
        self->mcu->step_timer_on();
        self->pulse.raw = 0;
        self->pulse.raw_last = 0;
    } else {
        self->drv->enabled = 0;
        self->ctrl->enabled = 0;
        self->ctrl->leso.en = 0;
        self->mcu->step_timer_off();
        self->mcu->step_count_set(0);
        self->pulse.raw = 0;
        self->pulse.raw_last = 0;
        self->pulse.set_angle(&self->pulse, self->pos * self->rad_per_count);
        self->pulse_angle = self->motion_dir > 0.0f ? self->pulse.pos * self->pulse.rad_per_count
                                                    : 6.2831855f - self->pulse.pos * self->pulse.rad_per_count;
    }
}
