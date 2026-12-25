/* mot_023 0x5f9c, driver method +0x18c: the chip temperature from ADC1 injected channel 2 (the internal sensor) and
 * the factory word at 0x1ffff720 (low half: the sensor's mV at the high half's temperature), at 4.3 mV per degree.
 * Kept and returned. GPLv3. */
#include "drv.h"

float drv_read_mcu_temp(Drv *self)
{
    uint32_t cal = *(uint32_t *)0x1ffff720;
    int16_t raw = self->mcu->adc_read(0, 2);
    float mv = raw * (self->adc_vref * (1000.0f / 4096.0f));

    self->mcu_temp = ((uint16_t)cal - mv) * (1.0f / 4.3f) + (uint16_t)(cal >> 16);
    return self->mcu_temp;
}
