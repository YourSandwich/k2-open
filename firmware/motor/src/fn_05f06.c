/* mot_023 0x5f06, driver method +0x184: phase current B in amperes (ADC2 injected channel 1, offset removed, sign
 * applied); keeps the raw sample. GPLv3. */
#include "drv.h"

float drv_current_b(Drv *self)
{
    int32_t raw = self->mcu->adc_read(1, 1);

    self->ib_raw = raw;
    return self->current_sign * self->adc_to_amps(self, raw - self->ib_offset);
}
