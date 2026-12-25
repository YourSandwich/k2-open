/* mot_023 0xb99c, sys+0x9f0: one protection round: the checks 0 2 3 5 7 8 9 and 1 2, a backup of each changed bit set,
 * the stall pin raised on a change in emergency pin mode 2, then both reports. GPLv3. */
#include "drv.h"
#include "sys.h"

void sys_protect_poll(Sys *self)
{
    self->protect.alarm_prev = self->protect.alarm;
    self->protect.err_prev = self->protect.err;
    self->protect_check(self, 0);
    self->protect_check(self, 2);
    self->protect_check(self, 3);
    self->protect_check(self, 5);
    self->protect_check(self, 7);
    self->protect_check(self, 8);
    self->protect_check(self, 9);
    self->err_check(self, 1);
    self->err_check(self, 2);
    if (self->protect.alarm_prev != self->protect.alarm) {
        self->protect.err_code_backup = self->protect.alarm;
    }
    if (self->protect.err_prev != self->protect.err) {
        self->protect.warning_code_backup = self->protect.err;
    }
    if (self->emergency_pin_mode == 2
        && (self->protect.alarm_prev != self->protect.alarm || self->protect.err_prev != self->protect.err)) {
        self->mcu->pin_high(self->drv->io[DRV_IO_STALL].num);
    }
    self->protect.report(&self->protect);
    self->protect.report_err(&self->protect);
}
