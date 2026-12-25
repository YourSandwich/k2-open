/* mot_023 0x5eca, driver method +0x180: phase current A in amperes (ADC1 injected channel 1, offset removed, sign
 * applied); keeps the raw sample. GPLv3. */
#include "drv.h"

float drv_current_a(Drv *self)
{
    int32_t raw = self->mcu->adc_read(0, 1);

    self->ia_raw = raw;
    return self->current_sign * self->adc_to_amps(self, raw - self->ia_offset);
}
