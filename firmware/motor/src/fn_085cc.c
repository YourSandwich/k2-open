/* mot_023 0x85cc (called by 0x874e): wires the control object: each part's period, cur_q and the second current
 * filter as copies, the field weakening's speed inputs, the FOC methods unless mode is 2 or 3, and the position,
 * speed and feed-forward speed sources by their selectors. GPLv3. */
#include "ctrl.h"

void ctrl_init(Ctrl *self)
{
    self->pos.ts = self->ts;
    self->pos.d_filter.ts = self->ts;
    self->spd.ts = self->ts;
    self->spd.d_filter.ts = self->ts;
    self->cur.ts = self->ts_cur;
    self->cur.d_filter.ts = self->ts_cur;
    self->leso.ts = self->ts;
    self->leso.td.ts = self->ts;
    self->aux_filter.ts = self->ts;
    self->iaib_filter[0].ts = self->ts_cur;
    self->spd_filter[0].ts = self->ts;
    self->spd_filter[1].ts = self->ts;
    self->spd_filter[2].ts = self->ts;
    self->spd_out_filter.ts = self->ts;
    self->z3_filter.ts = self->ts;
    self->td.ts = self->ts;
    self->cur_q = self->cur;
    self->iaib_filter[1] = self->iaib_filter[0];
    self->fwc.spd_ffd_src = &self->spd_ffd;
    self->fwc.spd_fdb_src = &self->spd_fdb;
    if (self->mode != 2 && self->mode != 3) {
        self->foc_step = ctrl_foc_step;
        self->foc_reset = ctrl_foc_reset;
    }
    switch (self->pos_src_sel) {
    case 0:
        self->pos_src = &self->leso_y_in;
        break;
    case 1:
        self->pos_src = &self->leso.z1;
        break;
    default:
        self->pos_src = &self->leso_y_in;
        break;
    }
    switch (self->spd_src_sel) {
    case 1:
        break;
    case 2:
        self->spd_src = &self->aux_filter.out;
        break;
    case 3:
        self->spd_src = &self->leso.z2;
        break;
    default:
        self->spd_src = &self->aux_in;
        break;
    }
    switch (self->ffd_speed_sel) {
    case 0:
        self->ffd_speed = &self->spd_ffd;
        break;
    case 1:
        self->ffd_speed = &self->spd_fdb;
        break;
    }
}
