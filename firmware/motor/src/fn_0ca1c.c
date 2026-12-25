/* mot_023 0xca1c, sys+0xa58: calibrates the electrical zero offset: holds ud_cal_set at eo_points electrical angles
 * forward, then back, averaging eo_samples encoder reads at each; the passes' means give max, min, spread and average
 * offset in pulses and degrees; a spread under the standard saves the average to flash as elec_offset. GPLv3. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ctrl.h"
#include "drv.h"
#include "enc.h"
#include "mcu.h"
#include "out.h"
#include "rvops.h"
#include "store.h"
#include "sys.h"

/* The float goes out byte by byte through store_peek, the store's 4-byte value buffer. */
static void eo_put_float(Sys *self, float v)
{
    store_peek.f = v;
    self->comm.put(&self->comm, store_peek.b[0]);
    self->comm.put(&self->comm, store_peek.b[1]);
    self->comm.put(&self->comm, store_peek.b[2]);
    self->comm.put(&self->comm, store_peek.b[3]);
}

/* Holds point i of eo_points, then the mean of eo_samples encoder reads, a spread over half a turn read as a wrap. */
static inline int32_t eo_point(Sys *self, int16_t i, int32_t *samples, int32_t half)
{
    int32_t sum = 0;
    int32_t max = -999999;
    int32_t min = 999999;
    int32_t avg;
    int16_t k;
    int16_t n;

    self->ctrl->dq.ud = self->ud_cal_set;
    self->ctrl->dq.uq = 0.0f;
    self->ctrl->dq.theta = (float)self->i16_5c
                           * fmodf((float)self->motor->pole_pairs * 6.2831855f / (float)self->eo_points * (float)i,
                                   6.2831855f);
    self->pwm_update(self);
    self->mcu->delay_ms(self->mcu, self->u16_4a);
    if (self->eo_samples == 0)
        return 0;
    for (k = 0; k < self->eo_samples; k++) {
        int32_t v = self->enc->update(self->enc);

        samples[k] = v;
        sum = add_w(sum, v);
        if (v > max)
            max = v;
        if (v < min)
            min = v;
        self->mcu->delay_ms(self->mcu, self->eo_sample_ms);
    }
    n = (int16_t)self->eo_samples;
    if (sub_w(max, min) > half) {
        if (n == 0)
            return 0;
        sum = 0;
        for (k = 0; k < self->eo_samples; k++) {
            if (samples[k] > half)
                samples[k] = sub_w(samples[k], self->enc->counts_per_turn);
            sum = add_w(sum, samples[k]);
        }
    }
    /* n is 0 here only when the field is set to 0 mid-loop; stock's div gives -1 then, as div_w does. */
    avg = div_w(sum, n);
    if (avg < 0)
        avg = add_w(avg, self->enc->counts_per_turn);
    return avg;
}

uint8_t sys_elec_offset_calibrate(Sys *self, uint16_t verbose, uint16_t reply)
{
    int32_t half = self->enc->counts_per_turn >> 1;
    float elec = (float)self->enc->counts_per_turn / self->motor->pole_pairs;
    float half_elec = elec * 0.5f;
    uint8_t report_en = self->protect.report_en;
    int32_t *samples;
    float *pos;
    float max;
    float min;
    float sum;
    float per_pulse;
    int16_t i;
    uint8_t retry;

    self->protect.report_en = 0;
    samples = malloc(self->eo_samples * sizeof(int32_t));
    pos = malloc(self->eo_points * sizeof(float));
    /* As stock, neither buffer is tested: a failed malloc goes on through address 0, and an int16 index past 32767
     * wraps. */
    if (verbose)
        puts("ElecZeroOffset calibration start\r");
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
    if (verbose)
        puts("-------forward start\r");
    self->eo_max = -99999999;
    self->eo_min = 99999999;
    for (i = 0; i < self->eo_points; i++) {
        int32_t avg = eo_point(self, i, samples, half);
        float p = fmodf((float)avg, elec);

        if (avg < self->eo_min)
            self->eo_min = avg;
        else if (avg > self->eo_max)
            self->eo_max = avg;
        if (verbose)
            printf("%d %ld %s\r\n", i, (long)fcvt_w_s(self->ctrl->dq.theta * 1000.0f), ftoa(p, 2));
        pos[i] = p;
    }
    self->eo_range = abs_w(sub_w(self->eo_max, self->eo_min));
    self->eo_turned = self->eo_range >= 10;
    if (verbose)
        puts("-------backward start\r");
    for (i = sub_w(self->eo_points, 1); i >= 0; i--) {
        float p = fmodf((float)eo_point(self, i, samples, half), elec);

        if (verbose)
            printf("%d %ld %s\r\n", i, (long)fcvt_w_s(self->ctrl->dq.theta * 1000.0f), ftoa(p, 2));
        if (fabsf(pos[i] - p) > half_elec)
            pos[i] = (pos[i] - elec + p) * 0.5f;
        else
            pos[i] = (pos[i] + p) * 0.5f;
    }
    self->ctrl->dq.ud = 0.0f;
    self->ctrl->dq.uq = 0.0f;
    self->ctrl->dq.theta = 0.0f;
    self->drv->enabled = 0;
    self->pwm_update(self);
    self->mcu->delay_ms(self->mcu, 500);
    self->protect.report_en = report_en;
    if (verbose)
        puts("average ---------------------\r");
    for (i = 0; i < self->eo_points; i++) {
        if (verbose)
            printf("%d\t %s \r\n", i, ftoa(pos[i], 2));
        self->mcu->delay_ms(self->mcu, 1);
    }
    if (verbose)
        puts("pos & zero offset ---------------------\r");
    sum = 0.0f;
    min = 999999.0f;
    max = -999999.0f;
    for (i = 0; i < self->eo_points; i += 4) {
        if (verbose) {
            char *a = ftoa(pos[i], 2);
            char *b = ftoa(fmodf(pos[i], elec), 2);

            printf("%d\t %s\t %s\t %s\t \r\n", i, a, b, ftoa(pos[i], 2));
        }
        max = fmax_s(max, pos[i]);
        min = fmin_s(min, pos[i]);
        sum += pos[i];
        self->mcu->delay_ms(self->mcu, 1);
    }
    if (fabsf(max - min) > half_elec) {
        sum = 0.0f;
        min = 999999.0f;
        max = -999999.0f;
        for (i = 0; i < self->eo_points; i += 4) {
            if (pos[i] > half_elec)
                pos[i] -= elec;
            if (verbose) {
                char *a = ftoa(pos[i], 2);
                char *b = ftoa(fmodf(pos[i], elec), 2);

                printf("repair:%d\t %s\t %s\t %s\t \r\n", i, a, b, ftoa(pos[i], 2));
            }
            max = fmax_s(max, pos[i]);
            min = fmin_s(min, pos[i]);
            sum += pos[i];
            self->mcu->delay_ms(self->mcu, 1);
        }
    }
    self->eo_max_pulse = max;
    self->eo_min_pulse = min;
    self->eo_err_pulse = max - min;
    self->eo_avg_pulse = sum * 4.0f / (float)self->eo_points;
    per_pulse = (float)self->motor->pole_pairs / (float)self->enc->counts_per_turn;
    self->eo_max_deg = per_pulse * (max * 360.0f);
    self->eo_min_deg = per_pulse * (min * 360.0f);
    self->eo_err_deg = per_pulse * ((max - min) * 360.0f);
    self->eo_avg_deg = per_pulse * 360.0f * self->eo_avg_pulse;
    self->elec_offset_err_deg = self->eo_err_deg;
    if (self->eo_turned && self->eo_err_deg < self->elec_angle_calibration_standar_deg) {
        self->eo_pass = 1;
        self->elec_offset = self->eo_avg_pulse;
        if (verbose)
            puts("Waiting......\r");
        self->mcu->delay_ms(self->mcu, 100);
        retry = 3;
        do {
            retry--;
            if (self->store->save_all(self->store))
                break;
            self->mcu->delay_ms(self->mcu, 500);
        } while (retry);
        self->store->hdr_read(self->store, &self->store->hdr_ram);
        self->store->hdr_ram.phase_order_invert = self->phase_order_invert;
        self->store->hdr_ram.elec_offset = self->elec_offset;
        self->store->hdr_ram.elec_offset_err_deg = self->elec_offset_err_deg;
        memcpy(self->store->hdr_ram.uuid, self->id_1e, sizeof self->store->hdr_ram.uuid);
        self->store->hdr_write(self->store, &self->store->hdr_ram);
        /* Stock reads a save on the last try as failed too. */
        if (retry == 0 && verbose)
            puts("Save All Variable To Flash Failed......\r");
    } else {
        self->eo_pass = 0;
    }
    if (reply == 1) {
        char *deg = ftoa(self->eo_max_deg, 2);

        printf("elec_angle_offset_max: %s (deg)| %s (pulse)\r\n", deg, ftoa(self->eo_max_pulse, 2));
        deg = ftoa(self->eo_min_deg, 2);
        printf("elec_angle_offset_min: %s (deg)| %s (pulse)\r\n", deg, ftoa(self->eo_min_pulse, 2));
        deg = ftoa(self->eo_err_deg, 2);
        printf("elec_angle_offset_err: %s (deg)| %s (pulse)\r\n", deg, ftoa(self->eo_err_pulse, 2));
        deg = ftoa(self->eo_avg_deg, 2);
        printf("elec_angle_offset_average: %s (deg)| %s (pulse)\r\n", deg, ftoa(self->eo_avg_pulse, 2));
        puts("\r");
        if (self->eo_pass)
            puts("Result: [pass]\r");
        else
            puts("Result: [failed]\r");
    } else if (reply == 2) {
        self->comm.put(&self->comm, self->eo_pass);
        eo_put_float(self, self->eo_err_deg);
        eo_put_float(self, self->eo_avg_pulse);
        self->reply_send(self);
    }
    free(pos);
    free(samples);
    return 1;
}
