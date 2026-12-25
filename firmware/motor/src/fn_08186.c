/* mot_023 0x8186, ctrl +0x95c (0x85cc installs it unless ctrl+0xe8 is 2 or 3): one FOC step. The observer, filters
 * and Park transform always run; when enabled == 1 the pos, spd and current loops with their clamps, the optional
 * feed-forwards, and the inverse Park of the duty clamped to +-1. GPLv3. */
#include <math.h>
#include "ctrl.h"

void ctrl_foc_step(Ctrl *self)
{
    float e, ff, x;
    Motor *m;
    int i;

    self->leso.u = self->spd.out + self->iq_dist;
    self->leso.y = self->leso_y_in;
    self->leso.step(&self->leso);
    self->leso.z3 = self->z3_filter.fn(&self->z3_filter, self->leso.z3);
    self->iq_dist = (self->iq_dist_in - self->leso.z3 * self->leso.z3k) / self->leso.b0;
    self->aux_filter.fn(&self->aux_filter, self->aux_in);
    self->pos_fdb = *self->pos_src;
    self->spd_fdb = *self->spd_src;
    self->dq.ia = self->iaib_filter[0].fn(&self->iaib_filter[0], self->ia_in);
    self->dq.ib = self->iaib_filter[1].fn(&self->iaib_filter[1], self->ib_in);
    if (self->theta_en == 0) {
        self->theta = 0.0f;
    }
    self->dq.theta = self->theta + self->theta_add;
    self->dq.park(&self->dq.id, &self->dq.iq, self->dq.ia, self->dq.ib, self->dq.theta);
    if (self->enabled == 1) {
        self->pos.ref = limitf(self->pos_ref_in + self->pos_ref_add, self->pos.ref_max);
        self->pos.fdb = self->pos_fdb;
        if (self->pos_wrap_en) {
            e = self->pos.ref - self->pos.fdb;
            if (e > 3.1415927f) {
                self->pos.fdb += 6.2831855f;
            } else if (e < -3.1415927f) {
                self->pos.ref += 6.2831855f;
            }
        }
        self->pos.step(&self->pos);
        ff = 0.0f;
        if (self->spd_ffd_en) {
            ff = limitf(self->spd_ffd, self->spd_ffd_max);
        }
        self->spd_ffd_out = ff;
        self->spd.ref = limitf(self->pos.out + self->spd_ref_add + ff, self->spd.ref_max);
        self->spd.fdb = self->spd_fdb;
        self->spd.step(&self->spd);
        for (i = 0; i < 3; i++) {
            self->spd.out = self->spd_filter[i].fn(&self->spd_filter[i], self->spd.out);
        }
        self->spd.out = self->spd_out_filter.fn(&self->spd_out_filter, self->spd.out);
        x = self->spd.out;
        if (self->en_ffd_idiq) {
            self->iq_ffd = limitf(self->iq_dist, self->iq_ffd_max);
            x += self->iq_ffd;
        } else {
            self->id_ffd = 0.0f;
            self->iq_ffd = 0.0f;
        }
        self->fwc.iq_in = x;
        self->fwc.step(&self->fwc);
        self->cur.ref = limitf(self->fwc.id_out + self->id_ffd + self->id_ref_add, self->cur.ref_max);
        self->cur.fdb = self->dq.id;
        self->cur.step(&self->cur);
        self->cur_q.ref = limitf(self->fwc.iq_out + self->iq_ref_add, self->cur_q.ref_max);
        self->cur_q.fdb = self->dq.iq;
        self->cur_q.step(&self->cur_q);
        if (self->en_ffd_uduq) {
            m = self->motor;
            m->bemf = m->Ke * *self->ffd_speed;
            self->ud_ffd = (self->R * self->cur.ref
                            - self->L * self->cur_q.ref * *self->ffd_speed * m->pole_pairs) / m->u_scale;
            self->uq_ffd = (self->R * self->cur_q.ref + m->bemf
                            + self->L * self->cur.ref * *self->ffd_speed * m->pole_pairs) / m->u_scale;
            self->ud_ffd = limitf(self->ud_ffd, self->u_ffd_max);
            self->uq_ffd = limitf(self->uq_ffd, self->u_ffd_max);
        } else {
            self->ud_ffd = 0.0f;
            self->uq_ffd = 0.0f;
        }
        self->dq.ud = fmaxf(fminf(self->cur.out + self->ud_add + self->ud_add2 + self->ud_ffd, 1.0f), -1.0f);
        self->dq.uq = fmaxf(fminf(self->cur_q.out + self->uq_add + self->uq_add2 + self->uq_ffd, 1.0f), -1.0f);
        self->dq.ipark(&self->dq.ualpha, &self->dq.ubeta, self->dq.ud, self->dq.uq, self->dq.theta);
    }
}
