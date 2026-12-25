/* mot_023 0xbc72, sys+0xa68: the current sensors' zero offsets: the first call starts with all duties at 1.0; each
 * later call skips adc_cal_skip samples, sums adc_cal_n of ia/ib, and stores their means in drv. Returns the done bit.
 * GPLv3. */
#include "drv.h"
#include "sys.h"

/* Defined in this file as in stock: GCC then forms their addresses once, through section anchors, as stock does. */
int32_t adc_cal_sum_a;
int32_t adc_cal_sum_b;
uint16_t adc_cal_state;
uint16_t adc_cal_count;

uint8_t sys_adc_cal(Sys *self)
{
    Drv *drv;

    if (adc_cal_state == 1) {
        self->mcu->adc_wait_injected();
        drv = self->drv;
        if (adc_cal_count >= drv->adc_cal_skip) {
            adc_cal_sum_a += drv->ia_raw;
            adc_cal_sum_b += drv->ib_raw;
        }
        adc_cal_count++;
        if (adc_cal_count == drv->adc_cal_skip + drv->adc_cal_n) {
            drv->ia_offset = adc_cal_sum_a / drv->adc_cal_n;
            drv->ib_offset = adc_cal_sum_b / drv->adc_cal_n;
            self->status.bit.adc_offset_ok = 1;
            adc_cal_state++;
            return 1;
        }
    } else if (adc_cal_state == 0) {
        adc_cal_sum_a = 0;
        adc_cal_sum_b = 0;
        adc_cal_count = 0;
        adc_cal_state = 1;
        self->status.bit.adc_offset_ok = 0;
        self->mcu->set_duties(self->mcu, 1.0f, 1.0f, 1.0f, 1.0f);
    }
    return self->status.bit.adc_offset_ok;
}
