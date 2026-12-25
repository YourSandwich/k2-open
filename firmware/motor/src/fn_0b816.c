/* mot_023 0xb816, sys+0x9e4: the stall check in emergency pin modes 1 and 3: stall_mode 1 compares |iq ref| with
 * stall_cur_A, 2 the position error with stall_pos_err_rad (mode 1) or +0x138 (mode 3); the pin follows. GPLv3. */
#include "ctrl.h"
#include "drv.h"
#include "sys.h"

void sys_stall_check(Sys *self)
{
    if (self->emergency_pin_mode == 1) {
        if (self->stall_mode == 1) {
            if (fabsf(self->ctrl->cur_q.ref) > self->stall_cur_A) {
                self->stalled = 1;
                self->stall_handler(self, self->stall_cur_A);
            } else {
                self->stalled = 0;
            }
        } else if (self->stall_mode == 2) {
            if (fabsf(self->ctrl->pos.e) > self->stall_pos_err_rad) {
                self->stalled = 1;
                self->stall_handler(self, self->stall_pos_err_rad);
            } else {
                self->stalled = 0;
            }
        }
    } else if (self->emergency_pin_mode == 3) {
        if (self->stall_mode == 1) {
            if (fabsf(self->ctrl->cur_q.ref) > self->stall_cur_A) {
                self->stalled = 1;
                self->stall_handler(self, self->stall_cur_A);
            } else {
                self->stalled = 0;
            }
        } else if (self->stall_mode == 2) {
            if (fabsf(self->ctrl->pos.e) > self->f_138) {
                self->stalled = 1;
                self->stall_handler(self, self->f_138);
            } else {
                self->stalled = 0;
            }
        }
    }
    if (self->emergency_pin_mode == 1 || self->emergency_pin_mode == 3) {
        if (self->stalled) {
            self->mcu->pin_high(self->drv->io[DRV_IO_STALL].num);
        } else {
            self->mcu->pin_low(self->drv->io[DRV_IO_STALL].num);
        }
    }
}
