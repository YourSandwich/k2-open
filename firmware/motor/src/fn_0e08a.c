/* mot_023 0xe08a, sys+0x9ec: with the alarm report on, sets err_raw bit 1 for a supply under power_voltage_min (id 1)
 * or bit 2 for an MCU over mcu_temp_max (id 2), then err = mask_18 & err_raw. GPLv3. */
#include "drv.h"
#include "sys.h"

void sys_err_check(Sys *self, uint16_t id)
{
    if (self->protect.report_en == 0) {
        return;
    }
    if (id == 1) {
        if (self->drv->vbus_V < self->protect.power_voltage_min) {
            self->protect.err_raw |= 2;
        }
    } else if (id == 2) {
        if (self->drv->mcu_temp > self->protect.mcu_temp_max) {
            self->protect.err_raw |= 4;
        }
    }
    self->protect.err = self->protect.mask_18 & self->protect.err_raw;
}
