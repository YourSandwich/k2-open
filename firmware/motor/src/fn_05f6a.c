/* mot_023 0x5f6a, driver method +0x188: the bus voltage from ADC2 injected channel 2, kept and returned. GPLv3. */
#include "drv.h"

float drv_read_vbus(Drv *self)
{
    int16_t raw = self->mcu->adc_read(1, 2);

    self->vbus_V = self->adc_vref * self->vbus_ratio / 4096.0f * raw;
    return self->vbus_V;
}
