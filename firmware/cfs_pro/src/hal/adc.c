/* CFS Pro main board: the converters, one channel at a time, 0x08014c7c-0x08014eeb of cfs6_236. GPLv3. */
#include "gd32f30x.h"
#include "hal.h"

#define CALIBRATION_POLLS 5000
#define CONVERSION_POLLS 10000

struct adc_input {
    uint32_t port;
    uint32_t pin;
};

struct adc_input adc_inputs[16] = {
    {GPIOA, GPIO_PIN_0}, {GPIOA, GPIO_PIN_1}, {GPIOA, GPIO_PIN_2}, {GPIOA, GPIO_PIN_3},
    {GPIOA, GPIO_PIN_4}, {GPIOA, GPIO_PIN_5}, {GPIOA, GPIO_PIN_6}, {GPIOA, GPIO_PIN_7},
    {GPIOB, GPIO_PIN_0}, {GPIOB, GPIO_PIN_1}, {GPIOC, GPIO_PIN_0}, {GPIOC, GPIO_PIN_1},
    {GPIOC, GPIO_PIN_2}, {GPIOC, GPIO_PIN_3}, {GPIOC, GPIO_PIN_4}, {GPIOC, GPIO_PIN_5},
};

void adc_calibrate(uint32_t adc)
{
    uint32_t polls = CALIBRATION_POLLS;

    ADC_CTL1(adc) |= ADC_CTL1_RSTCLB;
    while ((ADC_CTL1(adc) & ADC_CTL1_RSTCLB) && --polls)
        ;
    ADC_CTL1(adc) |= ADC_CTL1_CLB;
    polls = CALIBRATION_POLLS;
    while ((ADC_CTL1(adc) & ADC_CTL1_CLB) && --polls)
        ;
}

int adc_start(uint8_t adc, uint8_t channel)
{
    uint32_t periph;
    rcu_periph_enum clock;

    switch (adc) {
    default:
        periph = ADC0;
        break;
    case 1:
        periph = ADC1;
        break;
    case 2:
        periph = ADC2;
        break;
    }
    if (channel > 15) {
        LOG_E("ADC", "invalid channel");
        return 1;
    }
    switch (adc) {
    case 1:
        clock = RCU_ADC1;
        break;
    case 2:
        clock = RCU_ADC2;
        break;
    default:
        clock = RCU_ADC0;
        break;
    }
    rcu_periph_clock_enable(clock);
    rcu_adc_clock_config(RCU_CKADC_CKAPB2_DIV6);
    if (adc_inputs[channel].port == GPIOA)
        rcu_periph_clock_enable(RCU_GPIOA);
    else if (adc_inputs[channel].port == GPIOB)
        rcu_periph_clock_enable(RCU_GPIOB);
    else if (adc_inputs[channel].port == GPIOC)
        rcu_periph_clock_enable(RCU_GPIOC);
    gpio_init(adc_inputs[channel].port, GPIO_MODE_AIN, GPIO_OSPEED_10MHZ, adc_inputs[channel].pin);
    adc_channel_length_config(periph, ADC_REGULAR_CHANNEL, 1);
    adc_data_alignment_config(periph, ADC_DATAALIGN_RIGHT);
    adc_external_trigger_source_config(periph, ADC_REGULAR_CHANNEL, ADC0_1_2_EXTTRIG_REGULAR_NONE);
    adc_external_trigger_config(periph, ADC_REGULAR_CHANNEL, ENABLE);
    adc_regular_channel_config(periph, 0, channel, ADC_SAMPLETIME_55POINT5);
    adc_enable(periph);
    adc_calibrate(periph);
    return 0;
}

int adc_stop(uint8_t adc)
{
    uint32_t periph;

    switch (adc) {
    case 1:
        periph = ADC1;
        break;
    case 2:
        periph = ADC2;
        break;
    default:
        periph = ADC0;
        break;
    }
    adc_disable(periph);
    return 0;
}

uint32_t adc_read(uint8_t adc, uint8_t channel)
{
    uint32_t periph;
    uint32_t polls = CONVERSION_POLLS;

    switch (adc) {
    case 1:
        periph = ADC1;
        break;
    case 2:
        periph = ADC2;
        break;
    default:
        periph = ADC0;
        break;
    }
    adc_software_trigger_enable(periph, ADC_REGULAR_CHANNEL);
    while (!adc_flag_get(periph, ADC_FLAG_EOC) && --polls)
        ;
    adc_flag_clear(periph, ADC_FLAG_EOC);
    return adc_regular_data_read(periph);
}

/* Channel 16 is the chip's own sensor: 1.43 V at 25 degrees, 4.3 mV less for each degree more. */
float adc_mcu_temperature(void)
{
    uint32_t polls = CONVERSION_POLLS;
    uint32_t raw;

    rcu_periph_clock_enable(RCU_ADC0);
    rcu_adc_clock_config(RCU_CKADC_CKAPB2_DIV6);
    adc_channel_length_config(ADC0, ADC_REGULAR_CHANNEL, 1);
    adc_data_alignment_config(ADC0, ADC_DATAALIGN_RIGHT);
    adc_external_trigger_source_config(ADC0, ADC_REGULAR_CHANNEL, ADC0_1_2_EXTTRIG_REGULAR_NONE);
    adc_external_trigger_config(ADC0, ADC_REGULAR_CHANNEL, ENABLE);
    adc_regular_channel_config(ADC0, 0, ADC_CHANNEL_16, ADC_SAMPLETIME_239POINT5);
    adc_tempsensor_vrefint_enable();
    adc_enable(ADC0);
    adc_calibrate(ADC0);
    adc_software_trigger_enable(ADC0, ADC_REGULAR_CHANNEL);
    while (!adc_flag_get(ADC0, ADC_FLAG_EOC) && --polls)
        ;
    adc_flag_clear(ADC0, ADC_FLAG_EOC);
    raw = adc_regular_data_read(ADC0);
    adc_disable(ADC0);
    return (1.43f - raw * 3.3f / 4096) * 1000 / 4.3f + 25;
}
