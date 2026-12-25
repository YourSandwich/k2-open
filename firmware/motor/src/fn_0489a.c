/* mot_023 0x489a, HAL slot +0x90: ADC1 and ADC2 in injected simultaneous mode at PCLK2/8, calibrated, their
 * calibration values kept in the object. The regular trigger field gets the injected group's "none" value 0x7000,
 * as in stock: ADC_Init writes it into JEXTSEL. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_adc_init(Mcu *self)
{
    ADC_InitTypeDef init = {0};

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_ADC1, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_ADC2, ENABLE);
    RCC_ADCCLKConfig(RCC_PCLK2_Div8);

    ADC_DeInit(ADC1);
    init.ADC_Mode = ADC_Mode_InjecSimult;
    init.ADC_ScanConvMode = ENABLE;
    init.ADC_ContinuousConvMode = DISABLE;
    init.ADC_ExternalTrigConv = ADC_ExternalTrigInjecConv_None;
    init.ADC_DataAlign = ADC_DataAlign_Right;
    init.ADC_NbrOfChannel = 3;
    init.ADC_OutputBuffer = DISABLE;
    init.ADC_Pga = ADC_Pga_1;
    ADC_Init(ADC1, &init);
    ADC_InjectedSequencerLengthConfig(ADC1, 3);
    ADC_InjectedChannelConfig(ADC1, ADC_Channel_3, 1, ADC_SampleTime_28Cycles5);
    ADC_InjectedChannelConfig(ADC1, ADC_Channel_16, 2, ADC_SampleTime_239Cycles5);
    ADC_InjectedChannelConfig(ADC1, ADC_Channel_17, 3, ADC_SampleTime_239Cycles5);
    ADC_DMACmd(ADC1, ENABLE);
    ADC_Cmd(ADC1, ENABLE);
    ADC_BufferCmd(ADC1, DISABLE);
    ADC_ResetCalibration(ADC1);
    while (ADC_GetResetCalibrationStatus(ADC1)) {
    }
    ADC_StartCalibration(ADC1);
    while (ADC_GetCalibrationStatus(ADC1)) {
    }
    self->adc1_calibration = Get_CalibrationValue(ADC1);

    ADC_DeInit(ADC2);
    init.ADC_Mode = ADC_Mode_InjecSimult;
    init.ADC_ScanConvMode = ENABLE;
    init.ADC_ContinuousConvMode = DISABLE;
    init.ADC_ExternalTrigConv = ADC_ExternalTrigInjecConv_None;
    init.ADC_DataAlign = ADC_DataAlign_Right;
    init.ADC_NbrOfChannel = 2;
    init.ADC_OutputBuffer = DISABLE;
    init.ADC_Pga = ADC_Pga_1;
    ADC_Init(ADC2, &init);
    ADC_InjectedSequencerLengthConfig(ADC2, 2);
    ADC_InjectedChannelConfig(ADC2, ADC_Channel_2, 1, ADC_SampleTime_28Cycles5);
    ADC_InjectedChannelConfig(ADC2, ADC_Channel_1, 2, ADC_SampleTime_239Cycles5);
    ADC_SoftwareStartInjectedConvCmd(ADC2, ENABLE);
    ADC_Cmd(ADC2, ENABLE);
    ADC_BufferCmd(ADC2, DISABLE);
    ADC_ResetCalibration(ADC2);
    while (ADC_GetResetCalibrationStatus(ADC2)) {
    }
    ADC_StartCalibration(ADC2);
    while (ADC_GetCalibrationStatus(ADC2)) {
    }
    self->adc2_calibration = Get_CalibrationValue(ADC2);
    ADC_TempSensorVrefintCmd(ENABLE);
}
