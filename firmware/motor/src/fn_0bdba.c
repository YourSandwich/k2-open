/* mot_023 0xbdba, sys+0x9d8: the main loop's task. In run mode: receive, then the store, polls, trace, stall and
 * protection steps. Before it: the start-up stages (current offsets, then +0x1d4's step) until the status bits 0-7
 * and 9 are all set. Each call ends with the binary reply, the encoder register check and the task count. GPLv3. */
#include "drv.h"
#include "logger.h"
#include "out.h"
#include "store.h"
#include "sys.h"

void sys_task(Sys *self)
{
    if (self->u16_42 == 1) {
        self->comm.rx_ok = self->mcu->uart_rx_frame(self->mcu, &self->comm.rx_len);
        self->frame_poll(self);
        self->store->print_poll(self->store);
        self->help_list(self);
        self->help_show(self);
        self->drv->blink(self->drv);
        self->enable_poll(self);
        self->trace(self);
        self->zazen_poll(self);
        self->stall_check(self);
        self->version_print(self);
        self->drv->read_vbus(self->drv);
        self->drv->read_mcu_temp(self->drv);
        self->protect_poll(self);
    } else if (self->status.bit.mcu_ok && self->status.bit.encoder_ok && self->status.bit.driver_ok && self->status.bit.motor_ok
               && self->status.bit.controller_ok && self->status.bit.comm_ok && self->status.bit.adc_offset_ok
               && self->status.bit.init_done && self->status.bit.b9) {
        self->u16_42 = 1;
        self->tim1_steps = 0;
    } else {
        switch (self->stage) {
        case 0:
            if (self->adc_cal(self) == 1) {
                self->stage++;
            }
            break;
        case 1:
            if (self->ident_auto != 0 && self->ident_done == 0) {
                if (self->ident_on == 0) {
                    self->ident_save = 0;
                    self->ident_verbose = 0;
                    self->ident_reply = 0;
                    self->ident_on = 1;
                }
            } else {
                self->stage = 2;
                self->status.bit.b9 = 1;
            }
            break;
        default:
            break;
        }
        out_send_text();
    }
    if (self->logger->u16_0a == 0) {
        self->mcu->rs485_send_bin();
    }
    self->enc_reg_check(self, 0, 1);
    self->task_count++;
}
