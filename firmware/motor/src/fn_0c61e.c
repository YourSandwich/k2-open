/* mot_023 0xc61e, sys+0xa1c: runs the encoder's own calibration: register 0x0e = 0x58, then the field turns at a
 * speed ramped up and down over steps while the encoder's status (reg_113, high nibble 0xc when done) is polled;
 * reports the status as text (reply 1) or one frame byte (reply 2). GPLv3. */
#include <math.h>
#include <stdio.h>
#include "ctrl.h"
#include "drv.h"
#include "enc.h"
#include "mcu.h"
#include "rvops.h"
#include "sys.h"

void sys_enc_calibrate(Sys *self, uint16_t verbose, uint16_t reply)
{
    uint8_t report_en;
    float step_angle, inv_ramp_s, inv_ramp_u;
    uint16_t period, delay;
    int32_t steps;
    uint32_t ramp, i;

    if (verbose != 0) {
        printf("ElecZeroOffset calibration start\r\n");
    }
    report_en = self->protect.report_en;
    self->protect.report_en = 0;
    self->mcu->pin_low(self->drv->io[DRV_IO_PIN_138].num);
    self->drv->enabled = 1;
    self->ctrl->dq.ud = 0.0f;
    self->ctrl->dq.uq = 0.0f;
    self->ctrl->dq.theta = 0.0f;
    self->pwm_update(self);
    self->mcu->delay_ms(self->mcu, 500);
    step_angle = (float)self->motor->pole_pairs * 6.2831855f / (float)self->u32_60;
    self->ctrl->dq.uq = 0.0f;
    self->ctrl->dq.theta = 0.0f;
    self->ctrl->dq.ud = self->encoder_calibtate_official_ud_cal_set * 0.5f;
    period = (uint16_t)fcvt_wu_s(63661.96875f / (float)self->motor->pole_pairs * step_angle);
    steps = div_w(25000000, period);
    ramp = fcvt_wu_s((float)steps * 0.1f);
    self->pwm_update(self);
    self->mcu->delay_ms(self->mcu, 10);

    uint8_t wbuf[6] = {0x58};
    uint8_t rbuf[6] = {0};
    if (verbose == 0) {
        self->enc->read_reg(self->enc, 0x0e, rbuf, 1);
        self->enc->write_reg(self->enc, 0x0e, wbuf, 1);
        self->enc->read_reg(self->enc, 0x0e, rbuf, 1);
        self->enc->cmd_c0(self->enc);
        self->mcu->delay_ms(self->mcu, 6000);
    } else {
        printf("-------set calibration speed...\r\n");
        self->enc->read_reg(self->enc, 0x0e, rbuf, 1);
        printf("read buff: \r\n");
        printf("%#x ", rbuf[0]);
        printf("%#x ", rbuf[1]);
        printf("%#x ", rbuf[2]);
        printf("\r\n");
        self->enc->write_reg(self->enc, 0x0e, wbuf, 1);
        printf("write buff: \r\n");
        printf("%#x ", wbuf[0]);
        printf("%#x ", wbuf[1]);
        printf("%#x ", wbuf[2]);
        printf("\r\n");
        self->enc->read_reg(self->enc, 0x0e, rbuf, 1);
        printf("read buff: \r\n");
        printf("%#x ", rbuf[0]);
        printf("%#x ", rbuf[1]);
        printf("%#x ", rbuf[2]);
        printf("\r\n");
        self->enc->cmd_c0(self->enc);
        self->mcu->delay_ms(self->mcu, 6000);
        printf("EEPROM write finished!\r\n");
        printf("-------calibration start...\r\n");
    }

    inv_ramp_s = 1.0f / (float)(int32_t)ramp;
    inv_ramp_u = 1.0f / (float)ramp;
    self->ctrl->dq.ud = self->encoder_calibtate_official_ud_cal_set;
    i = 0;
    for (;;) {
        if (i < ramp) {
            self->mcu->pin_low(self->drv->io[DRV_IO_PIN_138].num);
            delay = (uint16_t)fcvt_wu_s((2.0f - (float)(int32_t)i * inv_ramp_u) * (float)period);
        } else if (i >= (uint32_t)(steps - ramp)) {
            self->mcu->pin_low(self->drv->io[DRV_IO_PIN_138].num);
            delay = (uint16_t)fcvt_wu_s(((float)(i - (steps - ramp)) * inv_ramp_s + 1.0f) * (float)period);
        } else {
            self->mcu->pin_high(self->drv->io[DRV_IO_PIN_138].num);
            delay = period;
            self->enc->reg_113 = self->enc->read_113(self->enc);
            if ((self->enc->reg_113 & 0xf0) == 0xc0) {
                self->mcu->pin_low(self->drv->io[DRV_IO_PIN_138].num);
                break;
            }
        }
        self->ctrl->dq.uq = 0.0f;
        self->ctrl->dq.theta = (float)self->i16_5c * fmodf(step_angle * (float)(int32_t)i, 6.2831855f);
        i++;
        self->pwm_update(self);
        self->mcu->delay_us(self->mcu, delay);
        if (i == (uint32_t)steps) {
            break;
        }
    }

    self->mcu->pin_low(self->drv->io[DRV_IO_PIN_138].num);
    self->ctrl->dq.ud = 0.0f;
    self->ctrl->dq.uq = 0.0f;
    self->pwm_update(self);
    self->mcu->delay_ms(self->mcu, 6500);
    self->protect.report_en = report_en;
    if (reply == 1) {
        printf("result: %#x\r\n", self->enc->reg_113);
    } else if (reply == 2) {
        self->comm.put(&self->comm, (self->enc->reg_113 >> 4) & 0x0f);
        self->reply_send(self);
    }
    if (verbose != 0) {
        printf("encoder calibrate finished!\r\n");
    }
}
