/* mot_023 0xd8c0, sys+0xa14: after a parameter change, with interrupts off: the timing, the parameters handed on, the
 * zazen count, and each part re-run through its init, setup, rescale or latch slot. GPLv3. */
#include "ch32v30x.h"
#include "ctrl.h"
#include "drv.h"
#include "enc.h"
#include "logger.h"
#include "sys.h"

void sys_rebuild(Sys *self)
{
    __disable_irq();
    sys_timing_update(self);
    sys_params_apply(self);
    self->zazen_trigger_count = self->zazen_trigger_time_s / self->zazen_period_s;
    self->enc->init(self->enc);
    self->drv->init(self->drv);
    self->motor->init(self->motor);
    self->ctrl->setup(self->ctrl);
    self->pulse.rescale(&self->pulse);
    self->protect.rescale(&self->protect);
    self->svpwm.init(&self->svpwm);
    self->logger->latch(self->logger);
    __enable_irq();
}
