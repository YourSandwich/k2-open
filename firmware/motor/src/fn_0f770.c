/* mot_023 0xf770, command 03 encoder_calibrate_official: with interrupts off, the phase order detect and the encoder
 * calibration, quiet with a frame reply for a frame, verbose with a text reply from the shell; then drive and control
 * off. GPLv3. */
#include "cmd.h"
#include "ctrl.h"
#include "drv.h"

void cmd_encoder_calibrate_official(Sys *self, void *arg)
{
    if (self->comm.from_frame == 1) {
        self->mcu->irq_disable();
        self->phase_order_detect(self, 0);
        self->enc_calibrate(self, 0, 2);
        self->drv->enabled = 0;
        self->ctrl->enabled = 0;
        self->mcu->irq_enable();
    } else {
        self->mcu->irq_disable();
        self->phase_order_detect(self, 1);
        self->enc_calibrate(self, 1, 1);
        self->drv->enabled = 0;
        self->ctrl->enabled = 0;
        self->mcu->irq_enable();
    }
}
