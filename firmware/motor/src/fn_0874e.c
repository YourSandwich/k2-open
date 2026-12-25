/* mot_023 0x874e (installed by 0x63ea): installs and runs ctrl_init, then every part's init (part_424's only when
 * set). Returns 1. GPLv3. */
#include "ctrl.h"

uint8_t ctrl_setup(Ctrl *self)
{
    int i;

    self->init = ctrl_init;
    ctrl_init(self);
    if (self->part_424.init) {
        self->part_424.init(&self->part_424);
    }
    self->pos.init(&self->pos);
    self->spd.init(&self->spd);
    self->cur.init(&self->cur);
    self->cur_q.init(&self->cur_q);
    self->leso.init(&self->leso);
    self->fwc.init(&self->fwc);
    self->aux_filter.init(&self->aux_filter);
    self->iaib_filter[0].init(&self->iaib_filter[0]);
    self->iaib_filter[1].init(&self->iaib_filter[1]);
    for (i = 0; i < 3; i++) {
        self->spd_filter[i].init(&self->spd_filter[i]);
    }
    self->spd_out_filter.init(&self->spd_out_filter);
    self->z3_filter.init(&self->z3_filter);
    self->dq.init(&self->dq);
    self->td.init(&self->td);
    return 1;
}
