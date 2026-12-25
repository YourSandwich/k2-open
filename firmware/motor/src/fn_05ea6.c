/* mot_023 0x5ea6, driver method +0x17c: ADC counts across the current-sense resistor to amperes. GPLv3. */
#include "drv.h"

float drv_adc_to_amps(Drv *self, int16_t raw)
{
    return self->adc_vref / 4096.0f * raw / (self->amp_gain * self->R_of_current_sample_ohm);
}
