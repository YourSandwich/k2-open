/* mot_023 0x66fe, Drv +0x160 (called by sys_construct): clears the driver board object, installs itself and
 * drv_init, and sets the board's defaults (24 V supply, 3.3 V ADC reference, gain 20, 50 mohm shunt) and the pin
 * table's modes. GPLv3. */
#include <string.h>
#include "drv.h"

void drv_construct(Drv *self)
{
    memset(self, 0, sizeof(Drv));
    self->power_supply_V = 24.0f;
    self->adc_vref = 3.3f;
    self->amp_gain = 20.0f;
    self->vbus_ratio = 11.234f;
#if MOT_VARIANT == 22
    self->R_of_current_sample_ohm = 0.02f;
#else
    self->R_of_current_sample_ohm = 0.05f;
#endif
    self->blink_period_s = 0.5f;
    self->R_add = 0.2f;
    self->f_38 = 2.5e-07f;
    self->f_3c = 1.5e-07f;
    self->f_40 = 6.0f;
    self->f_44 = 4.0f;
    self->construct = drv_construct;
    self->init = drv_init;
    self->enabled = 0;
    self->current_sign = -1;
    self->adc_cal_skip = 100;
    self->adc_cal_n = 3000;
    self->io[DRV_IO_LED].mode = 6;
    self->io[3].mode = 1;
    self->io[4].mode = 1;
    self->io[5].mode = 6;
    self->io[6].mode = 8;
    self->io[7].mode = 4;
    self->io[8].mode = 8;
    self->io[9].mode = 8;
    self->io[10].mode = 4;
#if MOT_VARIANT == 22
    self->io[11].mode = 4;
    self->io[12].mode = 4;
#endif
    self->io[15].mode = 8;
    self->io[16].mode = 8;
    self->io[17].mode = 8;
    self->io[18].mode = 8;
#if MOT_VARIANT == 22
    self->io[21].mode = 3;
#else
    self->io[21].mode = 4;
#endif
    self->io[22].mode = 4;
    self->io[DRV_IO_EN].mode = 4;
    self->io[DRV_IO_STALL].mode = 6;
    self->io[DRV_IO_PIN_128].mode = 6;
#if MOT_VARIANT != 22
    self->io[26].mode = 1;
#endif
    self->io[27].mode = 6;
#if MOT_VARIANT != 22
    self->io[28].mode = 6;
    self->io[29].mode = 6;
    self->io[30].mode = 6;
    self->io[31].mode = 6;
#endif
}
