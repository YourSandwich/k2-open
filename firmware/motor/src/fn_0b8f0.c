/* mot_023 0xb8f0, sys+0x9fc: while ctrl is enabled, writes one entry of the two 10-deep traces: the position loop
 * (sys+0xf0, feedback, reference, leso+0x24) and the speed loop (sys+0x100, feedback, feed-forward, leso u). GPLv3. */
#include "ctrl.h"
#include "sys.h"

void sys_trace(Sys *self)
{
    Ctrl *ctrl = self->ctrl;
    uint16_t i;

    if (ctrl->enabled == 1) {
        i = self->trace_idx;
        self->trace_pos[i].meas = self->angle_mech;
        self->trace_pos[i].fdb = ctrl->pos_fdb;
        self->trace_pos[i].ref = ctrl->pos_ref_in;
        self->trace_pos[i].aux = ctrl->leso.e;
        self->trace_spd[i].meas = self->spd_meas;
        self->trace_spd[i].fdb = ctrl->spd_fdb;
        self->trace_spd[i].ref = ctrl->spd_ffd;
        self->trace_spd[i].aux = ctrl->leso.u;
        self->trace_idx = (i + 1) % 10;
    }
}
