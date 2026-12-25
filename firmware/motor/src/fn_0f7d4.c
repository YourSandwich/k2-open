/* mot_023 0xf7d4, command 04 elec_offset_calibrate: as encoder_calibrate_official with the electrical offset in place
 * of the encoder calibration, then the parameters reloaded from flash; from a frame only when its first data byte is 0.
 * GPLv3. */
#include "cmd.h"
#include "ctrl.h"
#include "drv.h"
#include "store.h"

void cmd_elec_offset_calibrate(Sys *self, void *arg)
{
    if (self->comm.from_frame == 1) {
        if (self->comm.data[0] == 0) {
            self->mcu->irq_disable();
            self->phase_order_detect(self, 0);
            self->elec_offset_calibrate(self, 0, 2);
            self->drv->enabled = 0;
            self->ctrl->enabled = 0;
            self->store->load_all(self->store);
            self->mcu->irq_enable();
        }
    } else {
        self->mcu->irq_disable();
        self->phase_order_detect(self, 1);
        self->elec_offset_calibrate(self, 1, 1);
        self->drv->enabled = 0;
        self->ctrl->enabled = 0;
        self->store->load_all(self->store);
        self->mcu->irq_enable();
    }
}
