/* mot_023 0x5284, HAL slot +0x78: one ADC result once its conversion has ended: ADC2 for unit 1, else ADC1; ch 0
 * the regular result, 1-4 the injected ones. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

int16_t hal_adc_read(uint8_t unit, uint8_t ch)
{
    ADC_TypeDef *adc = ADC2;

    if (unit != 1) {
        adc = ADC1;
    }

    switch (ch) {
    case 0:
        while (ADC_GetFlagStatus(adc, ADC_FLAG_EOC) == RESET) {
        }
        return ADC_GetConversionValue(adc);
    case 1:
        while (ADC_GetFlagStatus(adc, ADC_FLAG_JEOC) == RESET) {
        }
        return ADC_GetInjectedConversionValue(adc, ADC_InjectedChannel_1);
    case 2:
        while (ADC_GetFlagStatus(adc, ADC_FLAG_JEOC) == RESET) {
        }
        return ADC_GetInjectedConversionValue(adc, ADC_InjectedChannel_2);
    case 3:
        while (ADC_GetFlagStatus(adc, ADC_FLAG_JEOC) == RESET) {
        }
        return ADC_GetInjectedConversionValue(adc, ADC_InjectedChannel_3);
    case 4:
        while (ADC_GetFlagStatus(adc, ADC_FLAG_JEOC) == RESET) {
        }
        return ADC_GetInjectedConversionValue(adc, ADC_InjectedChannel_4);
    default:
        return 0;
    }
}
