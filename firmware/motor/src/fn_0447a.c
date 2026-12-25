/* mot_023 0x447a, HAL slot +0xf4. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_adc_start_injected(void)
{
    ADC1->CTLR2 |= (uint32_t)0x00208000;
}
