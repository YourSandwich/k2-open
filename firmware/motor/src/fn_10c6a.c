/* mot_023 0x10c6a, command 11 emergency_pin_mode: for a frame only; data[0] 1-3 sets the mode, drives the stall pin
 * low and echoes the mode, 4 reads back the mode and the stall pin; other values get no reply. GPLv3. */
#include "cmd.h"
#include "drv.h"

void cmd_emergency_pin_mode(Sys *self, void *arg)
{
    if (self->comm.from_frame == 1) {
        switch (self->comm.data[0]) {
        case 1:
            self->emergency_pin_mode = 1;
            self->mcu->pin_low(self->drv->io[DRV_IO_STALL].num);
            self->comm.put(&self->comm, 1);
            break;
        case 2:
            self->emergency_pin_mode = 2;
            self->mcu->pin_low(self->drv->io[DRV_IO_STALL].num);
            self->comm.put(&self->comm, 2);
            break;
        case 3:
            self->emergency_pin_mode = 3;
            self->mcu->pin_low(self->drv->io[DRV_IO_STALL].num);
            self->comm.put(&self->comm, 3);
            break;
        case 4:
            self->comm.put(&self->comm, (uint8_t)self->emergency_pin_mode);
            self->comm.put(&self->comm, (uint8_t)self->mcu->pin_read(self->drv->io[DRV_IO_STALL].num));
            break;
        default:
            return;
        }
        self->reply_send(self);
    }
}
