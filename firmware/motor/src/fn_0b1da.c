/* mot_023 0xb1da, called by sys's rebuild methods and 0xb5xx: hands sys's periods and the motor's R, L and Ke to mcu,
 * ctrl and its parts, the single-turn mode to each of its users, and turns the protection's limits into counts. GPLv3. */
#include "ctrl.h"
#include "drv.h"
#include "enc.h"
#include "sys.h"

void sys_params_apply(Sys *self)
{
    self->mcu->pwm_period_s = self->pwm_period_s;
    self->ctrl->ts_30 = self->period_140_s;
    self->ctrl->ts_34 = self->period_144_s;
    self->mcu->task_period_s = self->task_period_s;
    self->ctrl->R = self->drv->R_add + self->motor->R;
    self->ctrl->leso.b0 = self->ctrl->leso.b0k * 6000.0f;
    self->ctrl->L = self->motor->L;
    self->ctrl->fwc.phi_e = self->motor->Ke / self->motor->pole_pairs;
    self->ctrl->fwc.Ld = self->motor->L;
    self->ctrl->fwc.pole_pairs = self->motor->pole_pairs;
    self->pulse.wrap_en = self->singleturn_control_mode;
    self->enc->single_turn = self->singleturn_control_mode;
    self->ctrl->pos_wrap_en = self->singleturn_control_mode;
    self->ctrl->td.wrap = self->singleturn_control_mode;
    self->ctrl->leso.wrap = self->singleturn_control_mode;
    self->mcu->counter_reload = self->pulse.period - 1;
    self->protect.ctrl_period_s = self->task_period_s;
    self->period_1b4_s = self->period_144_s;
    self->zazen_period_s = self->task_period_s;
    self->protect.limit_counts_0c = self->enc->counts_per_turn * self->protect.limit_turns_60;
    self->protect.limit_counts_10 = self->enc->counts_per_turn * self->protect.limit_turns_64;
}
