/* mot_023 0xe4f0, sys+0xa34: identifies the motor's phase resistance and inductance, one state per call while
 * ident_on: phase A, then phase B (two retries each), their resistance difference checked against
 * ident_r_diff_max_pct, then R and L reported and, with ident_save, stored as motor_R and motor_L. GPLv3. */
#include <stdio.h>
#include <string.h>
#include "ctrl.h"
#include "drv.h"
#include "out.h"
#include "store.h"
#include "sys.h"

/* Defined in this file as in stock: GCC then forms its address once, through a section anchor, as stock does. */
uint8_t ident_retry;

enum {
    IDENT_OK,
    IDENT_LOW_POWER,
    IDENT_UNSTABLE,
    IDENT_VALUE_ABNORMAL,
    IDENT_PHASE_NOT_CONNECTED,
    IDENT_R_DIFFERENT,
    IDENT_OTHER,
};

static void ident_measure_failed(Sys *self, uint8_t retry_step)
{
    if (ident_retry <= 1) {
        ident_retry++;
        self->ident_step = retry_step;
        return;
    }
    if (self->rl_err == 1)
        self->ident_err = IDENT_LOW_POWER;
    else if (self->rl_err == 3)
        self->ident_err = IDENT_VALUE_ABNORMAL;
    else if (self->rl_err == 2)
        self->ident_err = IDENT_UNSTABLE;
    else if (self->rl_err == 4)
        self->ident_err = IDENT_PHASE_NOT_CONNECTED;
    else
        self->ident_err = IDENT_OTHER;
    self->ident_step = 9;
}

/* The float goes out byte by byte through store_peek, the store's 4-byte value buffer. */
static void ident_put_float(Sys *self, float v)
{
    const uint8_t *b = store_peek.b;

    memcpy(&store_peek, &v, sizeof v);
    self->comm.put(&self->comm, b[0]);
    self->comm.put(&self->comm, b[1]);
    self->comm.put(&self->comm, b[2]);
    self->comm.put(&self->comm, b[3]);
}

static void ident_end(Sys *self)
{
    self->ident_on = 0;
    self->ident_done = 1;
    self->ident_step = 0;
}

void sys_motor_ident(Sys *self)
{
    float d, r, l;
    char *r_text;

    if (self->ident_on != 1) {
        return;
    }
    switch (self->ident_step) {
    case 0:
        self->protect.alarm_raw &= 0xffffc1ff;
        self->protect.alarm = self->protect.alarm_raw;
        self->drv->read_vbus(self->drv);
        self->err_check(self, 1);
        if (self->protect.err_raw & 2) {
            self->ident_err = IDENT_LOW_POWER;
            self->ident_step = 9;
        } else {
            self->control_switch(self, 0);
            ident_retry = 0;
            self->ident_done = 0;
            self->ident_err = IDENT_OK;
            self->ident_step = 1;
        }
        return;
    case 1:
        if (self->ident_verbose != 0) {
            printf("\r\n[Aphase]: %d\r\n", ident_retry);
        }
        self->rl_verbose = self->ident_verbose;
        self->rl_start = 1;
        self->rl_phase = 0;
        self->rl_reply = self->ident_reply;
        self->ident_step = 2;
        return;
    case 2:
        if (self->rl_done == 0) {
            return;
        }
        if (self->rl_err != 0) {
            ident_measure_failed(self, 1);
            return;
        }
        self->ident_R_a = self->rl_R;
        self->ident_L_a = self->rl_L;
        self->ident_step = 3;
        return;
    case 3:
        ident_retry = 0;
        self->ident_step = 4;
        return;
    case 4:
        if (self->ident_verbose != 0) {
            printf("\r\n[Bphase]: %d\r\n", ident_retry);
        }
        self->rl_verbose = self->ident_verbose;
        self->rl_start = 1;
        self->rl_phase = 1;
        self->rl_reply = self->ident_reply;
        self->ident_step = 5;
        return;
    case 5:
        if (self->rl_done == 0) {
            return;
        }
        if (self->rl_err != 0) {
            ident_measure_failed(self, 4);
            return;
        }
        self->ident_R_b = self->rl_R;
        self->ident_L_b = self->rl_L;
        self->ident_step = 6;
        return;
    case 6:
        d = (self->ident_R_a - self->ident_R_b) / self->motor->R;
        self->ident_r_diff = d >= 0.0f ? d : (self->ident_R_b - self->ident_R_a) / self->motor->R;
        if (self->ident_r_diff > self->ident_r_diff_max_pct * 0.01f) {
            if (self->ident_verbose != 0) {
                printf("\r\nressistance err(%%): %s\r\n", ftoa(self->ident_r_diff * 100.0f, 4));
            }
            self->ident_err = IDENT_R_DIFFERENT;
            self->ident_step = 9;
            return;
        }
        r = (self->ident_R_a + self->ident_R_b) * 0.5f;
        l = (self->ident_L_a + self->ident_L_b) * 0.5f;
        if (self->ident_reply == 1) {
            r_text = ftoa(r, 4);
            printf("\r\nR(ohm): %s | L(mH): %s\r\n", r_text, ftoa(l * 1000.0f, 4));
        } else if (self->ident_reply == 2) {
            ident_put_float(self, r);
            ident_put_float(self, l);
            self->reply_send(self);
        }
        if (self->ident_save != 0) {
            self->motor->R = r;
            self->motor->L = l;
            self->store->save_key(self->store, "motor_R");
            self->store->save_key(self->store, "motor_L");
        }
        self->rebuild(self);
        if (self->ident_verbose != 0) {
            printf("\r\nfinished!\r\n");
        }
        ident_end(self);
        return;
    case 9:
        if (self->ident_verbose != 0) {
            printf("\r\nfailed code: %d  ", self->ident_err);
            switch (self->ident_err) {
            case IDENT_LOW_POWER:
                printf("LowPower\r\n");
                break;
            case IDENT_UNSTABLE:
                printf("UnStable\r\n");
                break;
            case IDENT_VALUE_ABNORMAL:
                printf("ValueAbnormal\r\n");
                break;
            case IDENT_PHASE_NOT_CONNECTED:
                printf("MotorPhaseNotConnected\r\n");
                break;
            case IDENT_R_DIFFERENT:
                printf("MotorPhaseResistanceDifferent\r\n");
                break;
            case IDENT_OTHER:
                printf("OtherErr\r\n");
                break;
            }
        }
        ident_end(self);
        return;
    default:
        return;
    }
}
