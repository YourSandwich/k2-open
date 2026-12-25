/* mot_023 0xb6f6, sys+0x9dc: one PWM update: ctrl's dq voltages to alpha/beta, svpwm's direct modulation, and its
 * four duties to drv. GPLv3. */
#include "ctrl.h"
#include "drv.h"
#include "sys.h"

void sys_pwm_update(Sys *self)
{
    Dq *dq = &self->ctrl->dq;

    dq->ipark(&dq->ualpha, &dq->ubeta, dq->ud, dq->uq, dq->theta);
    self->svpwm.in_a = self->ctrl->dq.ualpha;
    self->svpwm.in_b = self->ctrl->dq.ubeta;
    self->svpwm.direct(&self->svpwm);
    self->drv->duty[0] = self->svpwm.duty[0];
    self->drv->duty[1] = self->svpwm.duty[1];
    self->drv->duty[2] = self->svpwm.duty[2];
    self->drv->duty[3] = self->svpwm.duty[3];
    self->drv->apply_duties(self->drv);
}
