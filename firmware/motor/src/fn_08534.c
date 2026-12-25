/* mot_023 0x8534, ctrl +0x960 (installed with 0x8186): resets the four loops, the filters but z3_filter, and the
 * observer from leso_y_in. GPLv3. */
#include "ctrl.h"

void ctrl_foc_reset(Ctrl *self)
{
    int i;

    self->pos.reset(&self->pos);
    self->spd.reset(&self->spd);
    self->cur.reset(&self->cur);
    self->cur_q.reset(&self->cur_q);
    self->aux_filter.reset(&self->aux_filter);
    self->iaib_filter[0].reset(&self->iaib_filter[0]);
    self->iaib_filter[1].reset(&self->iaib_filter[1]);
    for (i = 0; i < 3; i++) {
        self->spd_filter[i].reset(&self->spd_filter[i]);
    }
    self->spd_out_filter.reset(&self->spd_out_filter);
    self->leso.reset(&self->leso, self->leso_y_in, 0.0f, 0.0f);
}
