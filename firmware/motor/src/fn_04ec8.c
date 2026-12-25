/* mot_023 0x4ec8, HAL slot +0xac: TIM3 counts the STEP input (partial remap), up to the object's reload, with the
 * edge and the filter of parameters 63 and 64. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_step_counter_init(Mcu *self)
{
#if MOT_VARIANT == 22
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM3, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_AFIO, ENABLE);
    GPIO_PinRemapConfig(GPIO_PartialRemap_TIM3, ENABLE);
#else
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_AFIO, ENABLE);
    GPIO_PinRemapConfig(GPIO_PartialRemap_TIM3, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM3, ENABLE);
#endif
    TIM_CounterModeConfig(TIM3, TIM_CounterMode_Up);
    TIM_SetAutoreload(TIM3, self->counter_reload);
    TIM_ETRClockMode1Config(TIM3, TIM_ExtTRGPSC_OFF, TIM_ExtTRGPolarity_NonInverted,
                            self->input_pulse_counter_filter_level);
    if (self->input_pulse_counter_trigger_mode == 0) {
        TIM_TIxExternalClockConfig(TIM3, TIM_TIxExternalCLK1Source_TI1ED, TIM_ICPolarity_BothEdge,
                                   self->input_pulse_counter_filter_level);
    } else if (self->input_pulse_counter_trigger_mode == 1) {
        TIM_TIxExternalClockConfig(TIM3, TIM_TIxExternalCLK1Source_TI1, TIM_ICPolarity_Rising,
                                   self->input_pulse_counter_filter_level);
    } else if (self->input_pulse_counter_trigger_mode == 2) {
        TIM_TIxExternalClockConfig(TIM3, TIM_TIxExternalCLK1Source_TI1, TIM_ICPolarity_Falling,
                                   self->input_pulse_counter_filter_level);
    } else if (self->input_pulse_counter_trigger_mode == 3) {
        TIM_TIxExternalClockConfig(TIM3, TIM_TIxExternalCLK1Source_TI2, TIM_ICPolarity_Rising,
                                   self->input_pulse_counter_filter_level);
    } else {
        TIM_TIxExternalClockConfig(TIM3, TIM_TIxExternalCLK1Source_TI1, TIM_ICPolarity_Rising,
                                   self->input_pulse_counter_filter_level);
    }
}
