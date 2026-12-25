/* mot_023 0xddc6, sys+0x9e8: runs protection check id 0-13: each failed check sets its bit in alarm_raw and is
 * recorded, most also switch the control off; the identification's error maps to bits 9-13. Then alarm is
 * alarm_raw masked by mask_14. Cases in stock's block order. GPLv3. */
#include <math.h>
#include "ctrl.h"
#include "enc.h"
#include "rvops.h"
#include "sys.h"

static void protect_fault(Sys *self, uint32_t bit, uint16_t id)
{
    self->protect.alarm_raw |= bit;
    self->protect_record(self, id);
    self->control_switch(self, 0);
}

void sys_protect_check(Sys *self, uint16_t id)
{
    int32_t jump, delta;
    float id_abs, iq_abs;

    if (self->protect.report_en == 0) {
        return;
    }
    switch (id) {
    case 8:
        if (self->ctrl->enabled != 0 && fabsf(self->ctrl->pos.e) > self->protect.pos_tracking_error_maximum_rad) {
            self->protect.pos_tracking_count++;
            if (self->protect.pos_tracking_count > self->protect.limit_38) {
                protect_fault(self, 0x100, 8);
            }
        } else {
            self->protect.pos_tracking_count = 0;
        }
        break;
    case 7:
        delta = abs_w(self->pulse.delta);
        if ((float)delta / (float)(uint32_t)self->pulse.modulus > self->protect.limit_88) {
            protect_fault(self, 0x80, 7);
        }
        break;
    case 6:
        if (self->angle_mech > self->protect.limit_80 || self->angle_mech < self->protect.limit_84) {
            self->protect.alarm_raw |= 0x40;
            self->protect_record(self, 6);
        }
        break;
    case 1:
        if (self->enc->fresh == 0) {
            self->protect.alarm_raw |= 0x2;
            self->protect_record(self, 1);
        }
        break;
    case 0:
        jump = abs_w(sub_w(self->pos, self->pos_prev));
        if (jump < self->protect.limit_counts_0c && jump > self->protect.limit_counts_10) {
            protect_fault(self, 0x1, 0);
        }
        break;
    case 9 ... 13:
        switch (self->ident_err) {
        case 2:
            self->protect.alarm_raw |= 0x400;
            break;
        case 3:
            self->protect.alarm_raw |= 0x200;
            break;
        case 4:
            self->protect.alarm_raw |= 0x800;
            break;
        case 5:
            self->protect.alarm_raw |= 0x1000;
            break;
        case 6:
            self->protect.alarm_raw |= 0x2000;
            break;
        }
        self->protect_record(self, id);
        self->ident_err = 0;
        break;
    case 3:
        id_abs = fabsf(self->ctrl->dq.id);
        iq_abs = fabsf(self->ctrl->dq.iq);
        if (id_abs > self->protect.continuous_overcurrent_A || iq_abs > self->protect.continuous_overcurrent_A) {
            self->protect.overcurrent_clear_count = 0;
            self->protect.overcurrent_count++;
            if (self->protect.overcurrent_count > self->protect.limit_20) {
                protect_fault(self, 0x8, 3);
            }
        } else if (self->protect.overcurrent_clear_count >= self->protect.limit_28) {
            self->protect.overcurrent_count = 0;
        } else {
            self->protect.overcurrent_clear_count++;
        }
        break;
    case 5:
        if (fabsf(self->ctrl->spd_fdb) > self->protect.speed_over_limit_rad_s) {
            self->protect.speed_over_count++;
            if (self->protect.speed_over_count > self->protect.limit_30) {
                protect_fault(self, 0x20, 5);
            }
        } else {
            self->protect.speed_over_count = 0;
        }
        break;
    case 2:
        if (fabsf(self->ctrl->dq.id) > self->protect.peak_overcurrent_A
            || fabsf(self->ctrl->dq.iq) > self->protect.peak_overcurrent_A) {
            protect_fault(self, 0x4, 2);
        }
        break;
    }
    self->protect.alarm = self->protect.mask_14 & self->protect.alarm_raw;
}
