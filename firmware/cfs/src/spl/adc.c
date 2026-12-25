/* CFS board reference: the ADC's library calls the image holds (0x080228a4-0x08022d21). Follows GigaDevice's GD32F30x
 * firmware library, Copyright (c) 2020, GigaDevice Semiconductor Inc. (BSD, firmware/LICENSE.gigadevice), as far as the
 * image's code allows. GPLv3. */
#include "cfs0.h"

void adc_deinit(uint32_t adc_periph)
{
    uint32_t periph_reset;

    switch (adc_periph) {
    case ADC0:
        periph_reset = RCU_REGIDX_BIT(RCU_APB2RST_OFFSET, 9U);
        break;
    case ADC1:
        periph_reset = RCU_REGIDX_BIT(RCU_APB2RST_OFFSET, 10U);
        break;
    case ADC2:
        periph_reset = RCU_REGIDX_BIT(RCU_APB2RST_OFFSET, 15U);
        break;
    default:
        return;
    }
    rcu_periph_reset_enable(periph_reset);
    rcu_periph_reset_disable(periph_reset);
}

void adc_enable(uint32_t adc_periph)
{
    if (0U == (ADC_CTL1(adc_periph) & ADC_CTL1_ADCON)) {
        ADC_CTL1(adc_periph) |= ADC_CTL1_ADCON;
    }
}

void adc_disable(uint32_t adc_periph)
{
    ADC_CTL1(adc_periph) &= ~ADC_CTL1_ADCON;
}

void adc_calibration_enable(uint32_t adc_periph)
{
    ADC_CTL1(adc_periph) |= ADC_CTL1_RSTCLB;
    while (0U != (ADC_CTL1(adc_periph) & ADC_CTL1_RSTCLB)) {
    }
    ADC_CTL1(adc_periph) |= ADC_CTL1_CLB;
    while (0U != (ADC_CTL1(adc_periph) & ADC_CTL1_CLB)) {
    }
}

void adc_dma_mode_enable(uint32_t adc_periph)
{
    ADC_CTL1(adc_periph) |= ADC_CTL1_DMA;
}

void adc_dma_mode_disable(uint32_t adc_periph)
{
    ADC_CTL1(adc_periph) &= ~ADC_CTL1_DMA;
}

void adc_tempsensor_vrefint_enable(void)
{
    ADC_CTL1(ADC0) |= ADC_CTL1_TSVREN;
}

void adc_tempsensor_vrefint_disable(void)
{
    ADC_CTL1(ADC0) &= ~ADC_CTL1_TSVREN;
}

void adc_resolution_config(uint32_t adc_periph, uint32_t resolution)
{
    ADC_OVSAMPCTL(adc_periph) &= ~ADC_OVSAMPCTL_DRES;
    ADC_OVSAMPCTL(adc_periph) |= resolution;
}

void adc_discontinuous_mode_config(uint32_t adc_periph, uint32_t adc_channel_group, uint32_t length)
{
    ADC_CTL0(adc_periph) &= ~(ADC_CTL0_DISRC | ADC_CTL0_DISIC);
    switch (adc_channel_group) {
    case ADC_REGULAR_CHANNEL:
        ADC_CTL0(adc_periph) &= ~ADC_CTL0_DISNUM;
        ADC_CTL0(adc_periph) |= ((length - 1U) << 13) & ADC_CTL0_DISNUM;
        ADC_CTL0(adc_periph) |= ADC_CTL0_DISRC;
        break;
    case ADC_INSERTED_CHANNEL:
        ADC_CTL0(adc_periph) |= ADC_CTL0_DISIC;
        break;
    default:
        break;
    }
}

void adc_mode_config(uint32_t mode)
{
    ADC_CTL0(ADC0) &= ~ADC_CTL0_SYNCM;
    ADC_CTL0(ADC0) |= mode;
}

/* The function bits are the registers' own: scan and inserted-auto in CTL0, continuous in CTL1. */
void adc_special_function_config(uint32_t adc_periph, uint32_t function, uint32_t newvalue)
{
    if (0U != newvalue) {
        if (0U != (function & ADC_CTL0_SM)) {
            ADC_CTL0(adc_periph) |= ADC_CTL0_SM;
        }
        if (0U != (function & ADC_CTL0_ICA)) {
            ADC_CTL0(adc_periph) |= ADC_CTL0_ICA;
        }
        if (0U != (function & ADC_CTL1_CTN)) {
            ADC_CTL1(adc_periph) |= ADC_CTL1_CTN;
        }
    } else {
        if (0U != (function & ADC_CTL0_SM)) {
            ADC_CTL0(adc_periph) &= ~ADC_CTL0_SM;
        }
        if (0U != (function & ADC_CTL0_ICA)) {
            ADC_CTL0(adc_periph) &= ~ADC_CTL0_ICA;
        }
        if (0U != (function & ADC_CTL1_CTN)) {
            ADC_CTL1(adc_periph) &= ~ADC_CTL1_CTN;
        }
    }
}

void adc_data_alignment_config(uint32_t adc_periph, uint32_t data_alignment)
{
    if (0U != data_alignment) {
        ADC_CTL1(adc_periph) |= ADC_CTL1_DAL;
    } else {
        ADC_CTL1(adc_periph) &= ~ADC_CTL1_DAL;
    }
}

void adc_channel_length_config(uint32_t adc_periph, uint32_t adc_channel_group, uint32_t length)
{
    uint32_t field = (length - 1U) << 20;

    switch (adc_channel_group) {
    case ADC_REGULAR_CHANNEL:
        ADC_RSQ0(adc_periph) &= ~ADC_RSQ0_RL;
        ADC_RSQ0(adc_periph) |= field & ADC_RSQ0_RL;
        break;
    case ADC_INSERTED_CHANNEL:
        ADC_ISQ(adc_periph) &= ~ADC_ISQ_IL;
        ADC_ISQ(adc_periph) |= field & ADC_ISQ_IL;
        break;
    default:
        break;
    }
}

/* Ranks 0-5 sit in RSQ2, 6-11 in RSQ1, 12-15 in RSQ0, 5 bits each; channels 0-9 take SAMPT1, 10-17 SAMPT0, 3 bits
 * each. A rank or channel past those writes nothing. */
void adc_regular_channel_config(uint32_t adc_periph, uint32_t rank, uint32_t adc_channel, uint32_t sample_time)
{
    uint32_t shift;

    if (rank < 6U) {
        shift = 5U * rank;
        ADC_RSQ2(adc_periph) = (ADC_RSQ2(adc_periph) & ~(0x1FU << shift)) | (adc_channel << shift);
    } else if (rank < 12U) {
        shift = 5U * (rank - 6U);
        ADC_RSQ1(adc_periph) = (ADC_RSQ1(adc_periph) & ~(0x1FU << shift)) | (adc_channel << shift);
    } else if (rank < 16U) {
        shift = 5U * (rank - 12U);
        ADC_RSQ0(adc_periph) = (ADC_RSQ0(adc_periph) & ~(0x1FU << shift)) | (adc_channel << shift);
    }
    if (adc_channel < 10U) {
        shift = 3U * adc_channel;
        ADC_SAMPT1(adc_periph) = (ADC_SAMPT1(adc_periph) & ~(7U << shift)) | (sample_time << shift);
    } else if (adc_channel < 18U) {
        shift = 3U * (adc_channel - 10U);
        ADC_SAMPT0(adc_periph) = (ADC_SAMPT0(adc_periph) & ~(7U << shift)) | (sample_time << shift);
    }
}

/* The inserted sequence fills ISQ from its top: rank r sits at 5 x (r + 3 - length), a register shift. */
void adc_inserted_channel_config(uint32_t adc_periph, uint32_t rank, uint32_t adc_channel, uint32_t sample_time)
{
    uint32_t inserted_length = (ADC_ISQ(adc_periph) & ADC_ISQ_IL) >> 20;
    uint32_t shift = 5U * (rank + 3U - inserted_length);

    ADC_ISQ(adc_periph) = (ADC_ISQ(adc_periph) & ~lsl_reg(0x1FU, shift)) | lsl_reg(adc_channel, shift);
    if (adc_channel < 10U) {
        shift = 3U * adc_channel;
        ADC_SAMPT1(adc_periph) = (ADC_SAMPT1(adc_periph) & ~(7U << shift)) | (sample_time << shift);
    } else if (adc_channel < 18U) {
        shift = 3U * (adc_channel - 10U);
        ADC_SAMPT0(adc_periph) = (ADC_SAMPT0(adc_periph) & ~(7U << shift)) | (sample_time << shift);
    }
}

void adc_inserted_channel_offset_config(uint32_t adc_periph, uint32_t inserted_channel, uint32_t offset)
{
    uint32_t inserted_length = (ADC_ISQ(adc_periph) & ADC_ISQ_IL) >> 20;
    uint32_t num = 3U - (inserted_length - inserted_channel);

    if (num <= 3U) {
        ADC_IOFF(adc_periph, num) = offset & ADC_12BIT_DATA;
    }
}

void adc_external_trigger_config(uint32_t adc_periph, uint32_t adc_channel_group, uint32_t newvalue)
{
    if (0U != newvalue) {
        if (0U != (adc_channel_group & ADC_REGULAR_CHANNEL)) {
            ADC_CTL1(adc_periph) |= ADC_CTL1_ETERC;
        }
        if (0U != (adc_channel_group & ADC_INSERTED_CHANNEL)) {
            ADC_CTL1(adc_periph) |= ADC_CTL1_ETEIC;
        }
    } else {
        if (0U != (adc_channel_group & ADC_REGULAR_CHANNEL)) {
            ADC_CTL1(adc_periph) &= ~ADC_CTL1_ETERC;
        }
        if (0U != (adc_channel_group & ADC_INSERTED_CHANNEL)) {
            ADC_CTL1(adc_periph) &= ~ADC_CTL1_ETEIC;
        }
    }
}

void adc_external_trigger_source_config(uint32_t adc_periph, uint32_t adc_channel_group,
                                        uint32_t external_trigger_source)
{
    switch (adc_channel_group) {
    case ADC_REGULAR_CHANNEL:
        ADC_CTL1(adc_periph) &= ~ADC_CTL1_ETSRC;
        ADC_CTL1(adc_periph) |= external_trigger_source;
        break;
    case ADC_INSERTED_CHANNEL:
        ADC_CTL1(adc_periph) &= ~ADC_CTL1_ETSIC;
        ADC_CTL1(adc_periph) |= external_trigger_source;
        break;
    default:
        break;
    }
}

void adc_software_trigger_enable(uint32_t adc_periph, uint32_t adc_channel_group)
{
    if (0U != (adc_channel_group & ADC_REGULAR_CHANNEL)) {
        ADC_CTL1(adc_periph) |= ADC_CTL1_SWRCST;
    }
    if (0U != (adc_channel_group & ADC_INSERTED_CHANNEL)) {
        ADC_CTL1(adc_periph) |= ADC_CTL1_SWICST;
    }
}

uint16_t adc_regular_data_read(uint32_t adc_periph)
{
    return (uint16_t)ADC_RDATA(adc_periph);
}

uint16_t adc_inserted_data_read(uint32_t adc_periph, uint32_t inserted_channel)
{
    return (inserted_channel <= 3U) ? (uint16_t)ADC_IDATA(adc_periph, inserted_channel) : 0U;
}

uint32_t adc_sync_mode_convert_value_read(void)
{
    return ADC_RDATA(ADC0);
}

FlagStatus adc_flag_get(uint32_t adc_periph, uint32_t adc_flag)
{
    return (0U != (ADC_STAT(adc_periph) & adc_flag)) ? SET : RESET;
}

void adc_flag_clear(uint32_t adc_periph, uint32_t adc_flag)
{
    ADC_STAT(adc_periph) &= ~adc_flag;
}

/* An interrupt flag is the STAT bit (watchdog, end of conversion, end of inserted conversion) with its CTL0 enable. */
FlagStatus adc_interrupt_flag_get(uint32_t adc_periph, uint32_t adc_interrupt)
{
    uint32_t state, enable;

    switch (adc_interrupt) {
    case ADC_STAT_WDE:
        state = ADC_STAT(adc_periph) & ADC_STAT_WDE;
        enable = ADC_CTL0(adc_periph) & ADC_CTL0_WDEIE;
        break;
    case ADC_STAT_EOC:
        state = ADC_STAT(adc_periph) & ADC_STAT_EOC;
        enable = ADC_CTL0(adc_periph) & ADC_CTL0_EOCIE;
        break;
    case ADC_STAT_EOIC:
        state = ADC_STAT(adc_periph) & ADC_STAT_EOIC;
        enable = ADC_CTL0(adc_periph) & ADC_CTL0_EOICIE;
        break;
    default:
        return RESET;
    }
    return (0U != enable && 0U != state) ? SET : RESET;
}

void adc_interrupt_flag_clear(uint32_t adc_periph, uint32_t adc_interrupt)
{
    ADC_STAT(adc_periph) &= ~adc_interrupt;
}

void adc_interrupt_enable(uint32_t adc_periph, uint32_t adc_interrupt)
{
    if (0U != (adc_interrupt & ADC_STAT_WDE)) {
        ADC_CTL0(adc_periph) |= ADC_CTL0_WDEIE;
    }
    if (0U != (adc_interrupt & ADC_STAT_EOC)) {
        ADC_CTL0(adc_periph) |= ADC_CTL0_EOCIE;
    }
    if (0U != (adc_interrupt & ADC_STAT_EOIC)) {
        ADC_CTL0(adc_periph) |= ADC_CTL0_EOICIE;
    }
}

void adc_interrupt_disable(uint32_t adc_periph, uint32_t adc_interrupt)
{
    if (0U != (adc_interrupt & ADC_STAT_WDE)) {
        ADC_CTL0(adc_periph) &= ~ADC_CTL0_WDEIE;
    }
    if (0U != (adc_interrupt & ADC_STAT_EOC)) {
        ADC_CTL0(adc_periph) &= ~ADC_CTL0_EOCIE;
    }
    if (0U != (adc_interrupt & ADC_STAT_EOIC)) {
        ADC_CTL0(adc_periph) &= ~ADC_CTL0_EOICIE;
    }
}

void adc_watchdog_single_channel_enable(uint32_t adc_periph, uint32_t adc_channel)
{
    ADC_CTL0(adc_periph) &= ~(ADC_CTL0_RWDEN | ADC_CTL0_IWDEN | ADC_CTL0_WDSC | ADC_CTL0_WDCHSEL);
    ADC_CTL0(adc_periph) |= adc_channel;
    ADC_CTL0(adc_periph) |= ADC_CTL0_RWDEN | ADC_CTL0_IWDEN | ADC_CTL0_WDSC;
}

void adc_watchdog_group_channel_enable(uint32_t adc_periph, uint32_t adc_channel_group)
{
    ADC_CTL0(adc_periph) &= ~(ADC_CTL0_RWDEN | ADC_CTL0_IWDEN | ADC_CTL0_WDSC);
    switch (adc_channel_group) {
    case ADC_REGULAR_CHANNEL:
        ADC_CTL0(adc_periph) |= ADC_CTL0_RWDEN;
        break;
    case ADC_INSERTED_CHANNEL:
        ADC_CTL0(adc_periph) |= ADC_CTL0_IWDEN;
        break;
    case ADC_REGULAR_INSERTED_CHANNEL:
        ADC_CTL0(adc_periph) |= ADC_CTL0_RWDEN | ADC_CTL0_IWDEN;
        break;
    default:
        break;
    }
}

void adc_watchdog_disable(uint32_t adc_periph)
{
    ADC_CTL0(adc_periph) &= ~(ADC_CTL0_RWDEN | ADC_CTL0_IWDEN | ADC_CTL0_WDSC | ADC_CTL0_WDCHSEL);
}

void adc_watchdog_threshold_config(uint32_t adc_periph, uint32_t low_threshold, uint32_t high_threshold)
{
    ADC_WDLT(adc_periph) = low_threshold & ADC_12BIT_DATA;
    ADC_WDHT(adc_periph) = high_threshold & ADC_12BIT_DATA;
}

void adc_oversample_mode_config(uint32_t adc_periph, uint32_t mode, uint32_t shift, uint32_t ratio)
{
    if (ADC_OVSAMPCTL_TOVS == mode) {
        ADC_OVSAMPCTL(adc_periph) |= ADC_OVSAMPCTL_TOVS;
    } else {
        ADC_OVSAMPCTL(adc_periph) &= ~ADC_OVSAMPCTL_TOVS;
    }
    ADC_OVSAMPCTL(adc_periph) &= ~(ADC_OVSAMPCTL_OVSR | ADC_OVSAMPCTL_OVSS);
    ADC_OVSAMPCTL(adc_periph) |= shift | ratio;
}

void adc_oversample_mode_enable(uint32_t adc_periph)
{
    ADC_OVSAMPCTL(adc_periph) |= ADC_OVSAMPCTL_OVSEN;
}

void adc_oversample_mode_disable(uint32_t adc_periph)
{
    ADC_OVSAMPCTL(adc_periph) &= ~ADC_OVSAMPCTL_OVSEN;
}
