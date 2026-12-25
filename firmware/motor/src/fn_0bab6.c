/* mot_023 0xbab6, sys+0xa0c: one FOC cycle: encoder, angles, speed and phase currents in; the pulse reference through
 * ctrl's tracking differentiator; ctrl's FOC step and the slots +0xa34 and +0xa30; SVPWM duties out, phases 3 and 4
 * swapped when phase_order_invert is set. GPLv3. */
#include "ctrl.h"
#include "drv.h"
#include "enc.h"
#include "sys.h"

void sys_foc_cycle(Sys *self)
{
    float sign;

    self->pos_prev = self->pos;
    self->pos = self->enc->update(self->enc);
    self->angle_mech = self->mech_angle(self);
    self->spd_meas = self->speed(self);
    self->angle_elec = self->enc_elec_angle(self);
    self->ctrl->ia_in = self->drv->current_a(self->drv);
    if (self->phase_order_invert == 0) {
        sign = 1.0f;
    } else {
        sign = -1.0f;
    }
    self->ctrl->ib_in = self->drv->current_b(self->drv) * sign;
    self->dir_sample(self);
    self->pulse.update(&self->pulse);
    self->pulse_angle = self->motion_dir > 0.0f ? self->pulse.pos * self->pulse.rad_per_count
                                                : 6.2831855f - self->pulse.pos * self->pulse.rad_per_count;
    self->ctrl->td.in = self->pulse_angle;
    self->ctrl->td.step(&self->ctrl->td);
    self->pulse_angle = self->ctrl->td.out_x1;
    self->ref_v = self->ctrl->td.out_v;
    self->ref_a = self->ctrl->td.out_a;
    self->ctrl->pos_counts = self->pos;
    self->ctrl->pos_ref_in = self->pulse_angle;
    self->ctrl->spd_ffd = self->ref_v;
    self->ctrl->iq_dist_in = self->ref_a;
    self->ctrl->leso_y_in = self->angle_mech;
    self->ctrl->aux_in = self->spd_meas;
    self->ctrl->theta = self->angle_elec;
    self->ctrl->ud_add = 0.0f;
    self->ctrl->uq_add = 0.0f;
    self->ctrl->foc_step(self->ctrl);
    self->motor_ident(self);
    self->rl_measure(self);
    self->svpwm.in_a = self->ctrl->dq.ualpha + self->ualpha_add;
    self->svpwm.in_b = self->ctrl->dq.ubeta + self->ubeta_add;
    self->svpwm.direct(&self->svpwm);
    if (self->phase_order_invert == 0) {
        self->drv->duty[0] = self->svpwm.duty[0];
        self->drv->duty[1] = self->svpwm.duty[1];
        self->drv->duty[2] = self->svpwm.duty[2];
        self->drv->duty[3] = self->svpwm.duty[3];
    } else {
        self->drv->duty[0] = self->svpwm.duty[0];
        self->drv->duty[1] = self->svpwm.duty[1];
        self->drv->duty[2] = self->svpwm.duty[3];
        self->drv->duty[3] = self->svpwm.duty[2];
    }
    self->drv->apply_duties(self->drv);
}
