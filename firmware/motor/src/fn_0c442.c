/* mot_023 0xc442, sys+0xa18: finds the phase order: holds the rotor at ud_cal_set, steps the field a quarter turn four
 * times in the i16_5c direction and reads the encoder each time; phase_order_invert is 0 when the four positions rise
 * in that direction, else 1, and is saved to the store by name. The alarm report is off meanwhile. GPLv3. */
#include <stdio.h>
#include "ctrl.h"
#include "drv.h"
#include "enc.h"
#include "store.h"
#include "sys.h"

void sys_phase_order_detect(Sys *self, uint16_t verbose)
{
    int32_t pos[4] = { 0, 0, 0, 0 };
    uint8_t report_en = self->protect.report_en;
    int32_t d;
    int i;

    self->protect.report_en = 0;
    if (verbose) {
        printf("CheckMotorPhaseOrder start\r\n");
    }
    self->drv->enabled = 1;
    self->ctrl->dq.ud = 0.0f;
    self->ctrl->dq.uq = 0.0f;
    self->ctrl->dq.theta = 0.0f;
    self->pwm_update(self);
    self->mcu->delay_ms(self->mcu, 500);
    self->ctrl->dq.ud = self->ud_cal_set;
    self->ctrl->dq.uq = 0.0f;
    self->ctrl->dq.theta = 0.0f;
    self->pwm_update(self);
    self->mcu->delay_ms(self->mcu, self->u16_4a * 2);
    for (i = 0; i < 4; i++) {
        self->ctrl->dq.ud = self->ud_cal_set;
        self->ctrl->dq.uq = 0.0f;
        self->ctrl->dq.theta = (float)(self->i16_5c * i) * 1.5707964f;
        self->pwm_update(self);
        self->mcu->delay_ms(self->mcu, self->u16_4a);
        pos[i] = self->enc->update(self->enc);
        if (verbose) {
            printf("encoder_read[%d]: %ld\r\n", i, (long)pos[i]);
        }
    }
    self->drv->enabled = 0;
    self->ctrl->dq.ud = 0.0f;
    self->ctrl->dq.uq = 0.0f;
    self->ctrl->dq.theta = 0.0f;
    self->pwm_update(self);
    self->protect.report_en = report_en;
    d = self->i16_5c;
    if (d * pos[0] < d * pos[1] && d * pos[1] < d * pos[2] && d * pos[2] < d * pos[3]) {
        self->phase_order_invert = 0;
    } else {
        self->phase_order_invert = 1;
    }
    if (verbose) {
        printf("phase_order_invert: %d\r\n", self->phase_order_invert);
    }
    self->mcu->delay_ms(self->mcu, 100);
    self->store->save_key(self->store, "phase_order_invert");
}
