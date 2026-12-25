/* mot_023 0xe8fe, sys+0xa30: measures one phase's resistance and inductance from a voltage step, one state per call
 * while rl_start: rest, sample the current into rl_cur, find where it settles, then R from the settled current and L
 * from the half-rise time; rl_err 1 protection, 2 never settled, 3 R or L out of range, 4 no current. GPLv3. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ctrl.h"
#include "drv.h"
#include "out.h"
#include "store.h"
#include "sys.h"

/* Defined in this file as in stock: GCC then forms their addresses once, through section anchors, as stock does. */
float *rl_src, *rl_dst;

/* The float goes out byte by byte through store_peek, the store's 4-byte value buffer. */
static void rl_put_float(Sys *self, float v)
{
    store_peek.f = v;
    self->comm.put(&self->comm, store_peek.b[0]);
    self->comm.put(&self->comm, store_peek.b[1]);
    self->comm.put(&self->comm, store_peek.b[2]);
    self->comm.put(&self->comm, store_peek.b[3]);
}

void sys_rl_measure(Sys *self)
{
    Ctrl *ctrl;
    uint16_t i;
    uint16_t j;
    float prev;

    if (self->rl_start == 0)
        return;
    switch (self->rl_state) {
    case 0:
        self->err_check(self, 1);
        if (self->protect.err_raw & 2) {
            self->rl_err = 1;
            self->rl_state = 6;
            break;
        }
        self->rl_done = 0;
        self->rl_err = 0;
        self->ualpha_add = 0.0f;
        self->ubeta_add = 0.0f;
        ctrl = self->ctrl;
        if (self->rl_phase == 0) {
            rl_dst = &self->ualpha_add;
            rl_src = &ctrl->ia_in;
        } else if (self->rl_phase == 1) {
            rl_dst = &self->ubeta_add;
            rl_src = &ctrl->ib_in;
        }
        self->rl_u = self->f_1b8[0];
        ctrl->enabled = 0;
        ctrl->foc_reset(ctrl);
        /* As stock: another rl_phase keeps the last pointers, NULL before the first run. */
        *rl_dst = self->rl_u;
        self->drv->enabled = 1;
        self->rl_tick = 0;
        self->rl_state = 1;
        break;
    case 1:
        if (self->rl_tick < self->rl_rest / 2) {
            self->rl_tick++;
        } else if (self->rl_tick < self->rl_rest) {
            *rl_dst = 0.0f;
            self->rl_tick++;
        } else {
            self->rl_state = 2;
        }
        break;
    case 2:
        /* As stock: neither buffer is tested, and only rl_n and rl_win bytes of them are cleared. */
        self->rl_cur = malloc(self->rl_n * sizeof(float));
        memset(self->rl_cur, 0, self->rl_n);
        self->rl_diff = malloc(self->rl_win * sizeof(float));
        memset(self->rl_diff, 0, self->rl_win);
        *rl_dst = self->rl_u;
        self->rl_cur[0] = *rl_src;
        self->rl_idx = 1;
        self->rl_state = 3;
        break;
    case 3:
        if (self->rl_idx < self->rl_n) {
            self->rl_cur[self->rl_idx] = *rl_src;
            self->rl_idx++;
        } else {
            self->ualpha_add = 0.0f;
            self->ubeta_add = 0.0f;
            self->drv->enabled = 0;
            self->rl_state = 4;
        }
        break;
    case 4:
        /* As stock: rl_n 0 reads rl_cur[0] of a 0-byte buffer, and rl_win 0 shifts 65535 floats past rl_diff. */
        prev = self->rl_cur[0];
        self->rl_stable = 0;
        for (i = 1; i < self->rl_n; i++) {
            float sum = 0.0f;
            uint8_t rising = 1;

            for (j = self->rl_win - 1; j > 0; j--)
                self->rl_diff[j] = self->rl_diff[j - 1];
            self->rl_diff[0] = self->rl_cur[i] - prev;
            prev = self->rl_cur[i];
            for (j = 0; j < self->rl_win; j++) {
                sum += self->rl_diff[j];
                if (!(self->rl_diff[j] >= 0.0f))
                    rising = 0;
            }
            if (!rising && i > self->rl_win && fabsf(sum) < self->rl_settle_max) {
                self->rl_i_final = prev;
                self->rl_stable = 1;
                self->rl_t_final = i * self->period_1b4_s;
                if (self->rl_verbose) {
                    printf("i_final:%d\r\n", i);
                    printf("tf_final:%s\r\n", ftoa(self->rl_t_final, 4));
                    printf("final_value:%s\r\n", ftoa(self->rl_i_final, 4));
                }
            }
            if (self->rl_stable)
                break;
        }
        if (self->rl_verbose) {
            printf("break_i:%d\r\n", i - 1);
            printf("break_cur:%s\r\n", ftoa(self->rl_cur[i - 1], 4));
            printf("break_is_stable:%d\r\n", self->rl_stable);
            printf("break_final_value:%s\r\n", ftoa(self->rl_i_final, 4));
        }
        for (j = 0; j < self->rl_n; j++) {
            if (self->rl_cur[j] >= self->rl_i_final * 0.5f) {
                Drv *drv = self->drv;

                self->rl_td = self->period_1b4_s * j;
                self->rl_tc = self->rl_td * 1.4492754f;
                self->rl_tr = self->rl_tc * 2.2f;
                self->rl_ts = self->rl_tc * 3.0f;
                self->rl_R = (self->rl_u - 2.0f * (drv->f_38 + drv->f_3c) / self->period_1b4_s)
                             * drv->power_supply_V / self->rl_i_final - drv->R_add;
                self->rl_L = self->rl_tc * self->rl_R;
                if (self->rl_verbose) {
                    printf("i_td:%d\r\n", j);
                    printf("Tc:%s\r\n", ftoa(self->rl_tc, 4));
                    printf("td:%s\r\n", ftoa(self->rl_td, 4));
                    printf("tr:%s\r\n", ftoa(self->rl_tr, 4));
                    printf("ts:%s\r\n", ftoa(self->rl_ts, 4));
                }
                if (self->rl_reply == 1) {
                    char *r_text = ftoa(self->rl_R, 4);

                    printf("\r\nR(ohm):%s L(mH):%s\r\n", r_text, ftoa(self->rl_L * 1000.0f, 4));
                } else if (self->rl_reply == 2) {
                    rl_put_float(self, self->rl_R);
                    rl_put_float(self, self->rl_L);
                    self->reply_send(self);
                }
                break;
            }
        }
        if (self->rl_stable == 1 && fabsf(self->rl_i_final) < 0.1f && j < 10) {
            self->rl_err = 4;
            self->rl_state = 6;
        } else if (self->rl_stable == 0) {
            self->rl_err = 2;
            self->rl_state = 6;
        } else if (self->rl_R < self->rl_R_min || self->rl_R > self->rl_R_max || self->rl_L < self->rl_L_min
                   || self->rl_L > self->rl_L_max) {
            self->rl_err = 3;
            self->rl_state = 6;
        } else {
            self->rl_state = 5;
        }
        break;
    case 5:
    case 6:
        if (self->rl_cur)
            free(self->rl_cur);
        if (self->rl_diff)
            free(self->rl_diff);
        self->rl_start = 0;
        self->rl_done = 1;
        self->rl_state = 0;
        break;
    }
}
