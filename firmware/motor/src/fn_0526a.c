/* mot_023 0x526a, HAL slot +0xf8. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_adc_wait_injected(void)
{
    while (ADC_GetFlagStatus(ADC1, ADC_FLAG_JEOC) == RESET) {
    }
}
