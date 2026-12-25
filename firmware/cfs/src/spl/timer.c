/* CFS board reference: the timers' library calls the image holds (0x08023a50-0x0802465b). Follows GigaDevice's
 * GD32F30x firmware library, Copyright (c) 2020, GigaDevice Semiconductor Inc. (BSD, firmware/LICENSE.gigadevice), as
 * far as the image's code allows. GPLv3. */
#include "cfs0.h"

/* Channels 0-1 sit in CHCTL0, 2-3 in CHCTL1, each 8 bits from bit 0 or 8. */
static volatile uint32_t *timer_chctl(uint32_t timer_periph, uint32_t channel)
{
    return (channel < TIMER_CH_2) ? &TIMER_CHCTL0(timer_periph) : &TIMER_CHCTL1(timer_periph);
}

/* Channel 0-3 as an input: enable, polarity, selection and filter, the enable written last. Channel 3 has no
 * complementary polarity bit to clear. */
static void timer_input_channel_config(uint32_t timer_periph, uint32_t channel, uint32_t polarity, uint32_t selection,
                                       uint32_t filter)
{
    uint32_t en = 4U * channel;
    uint32_t ms = 8U * (channel & 1U);
    uint32_t polarity_bits = (TIMER_CH_3 == channel) ? BIT(1) : (BIT(1) | BIT(3));

    TIMER_CHCTL2(timer_periph) &= ~BIT(en);
    TIMER_CHCTL2(timer_periph) &= ~(polarity_bits << en);
    TIMER_CHCTL2(timer_periph) |= polarity << en;
    *timer_chctl(timer_periph, channel) &= ~(3U << ms);
    *timer_chctl(timer_periph, channel) |= selection << ms;
    *timer_chctl(timer_periph, channel) &= ~(0xF0U << ms);
    *timer_chctl(timer_periph, channel) |= filter << (ms + 4U);
    TIMER_CHCTL2(timer_periph) |= BIT(en);
}

void timer_deinit(uint32_t timer_periph)
{
    uint32_t periph_reset;

    switch (timer_periph) {
    case TIMER0:
        periph_reset = RCU_REGIDX_BIT(RCU_APB2RST_OFFSET, 11U);
        break;
    case TIMER1:
        periph_reset = RCU_REGIDX_BIT(RCU_APB1RST_OFFSET, 0U);
        break;
    case TIMER2:
        periph_reset = RCU_REGIDX_BIT(RCU_APB1RST_OFFSET, 1U);
        break;
    case TIMER3:
        periph_reset = RCU_REGIDX_BIT(RCU_APB1RST_OFFSET, 2U);
        break;
    case TIMER4:
        periph_reset = RCU_REGIDX_BIT(RCU_APB1RST_OFFSET, 3U);
        break;
    case TIMER5:
        periph_reset = RCU_REGIDX_BIT(RCU_APB1RST_OFFSET, 4U);
        break;
    case TIMER6:
        periph_reset = RCU_REGIDX_BIT(RCU_APB1RST_OFFSET, 5U);
        break;
    case TIMER7:
        periph_reset = RCU_REGIDX_BIT(RCU_APB2RST_OFFSET, 13U);
        break;
    default:
        return;
    }
    rcu_periph_reset_enable(periph_reset);
    rcu_periph_reset_disable(periph_reset);
}

void timer_struct_para_init(timer_parameter_struct *initpara)
{
    initpara->prescaler = 0U;
    initpara->alignedmode = 0U;
    initpara->counterdirection = 0U;
    initpara->period = 65535U;
    initpara->clockdivision = 0U;
    initpara->repetitioncounter = 0U;
}

/* Timers 5 and 6 have no direction, alignment or clock division; only 0 and 7 have a repetition counter. */
void timer_init(uint32_t timer_periph, const timer_parameter_struct *initpara)
{
    TIMER_PSC(timer_periph) = initpara->prescaler;
    if (TIMER0 == timer_periph || TIMER1 == timer_periph || TIMER2 == timer_periph || TIMER3 == timer_periph ||
        TIMER4 == timer_periph || TIMER7 == timer_periph) {
        TIMER_CTL0(timer_periph) &= ~(TIMER_CTL0_DIR | TIMER_CTL0_CAM);
        TIMER_CTL0(timer_periph) |= initpara->alignedmode;
        TIMER_CTL0(timer_periph) |= initpara->counterdirection;
    }
    TIMER_CAR(timer_periph) = initpara->period;
    if (TIMER5 != timer_periph && TIMER6 != timer_periph) {
        TIMER_CTL0(timer_periph) &= ~TIMER_CTL0_CKDIV;
        TIMER_CTL0(timer_periph) |= initpara->clockdivision;
    }
    if (TIMER0 == timer_periph || TIMER7 == timer_periph) {
        TIMER_CREP(timer_periph) = initpara->repetitioncounter;
    }
    TIMER_SWEVG(timer_periph) |= TIMER_SWEVG_UPG;
}

void timer_enable(uint32_t timer_periph)
{
    TIMER_CTL0(timer_periph) |= TIMER_CTL0_CEN;
}

void timer_disable(uint32_t timer_periph)
{
    TIMER_CTL0(timer_periph) &= ~TIMER_CTL0_CEN;
}

void timer_auto_reload_shadow_enable(uint32_t timer_periph)
{
    TIMER_CTL0(timer_periph) |= TIMER_CTL0_ARSE;
}

void timer_auto_reload_shadow_disable(uint32_t timer_periph)
{
    TIMER_CTL0(timer_periph) &= ~TIMER_CTL0_ARSE;
}

void timer_update_event_enable(uint32_t timer_periph)
{
    TIMER_CTL0(timer_periph) &= ~TIMER_CTL0_UPDIS;
}

void timer_update_event_disable(uint32_t timer_periph)
{
    TIMER_CTL0(timer_periph) |= TIMER_CTL0_UPDIS;
}

void timer_counter_alignment(uint32_t timer_periph, uint32_t aligned)
{
    TIMER_CTL0(timer_periph) &= ~TIMER_CTL0_CAM;
    TIMER_CTL0(timer_periph) |= aligned;
}

void timer_counter_up_direction(uint32_t timer_periph)
{
    TIMER_CTL0(timer_periph) &= ~TIMER_CTL0_DIR;
}

void timer_counter_down_direction(uint32_t timer_periph)
{
    TIMER_CTL0(timer_periph) |= TIMER_CTL0_DIR;
}

void timer_prescaler_config(uint32_t timer_periph, uint32_t prescaler, uint32_t pscreload)
{
    TIMER_PSC(timer_periph) = prescaler;
    if (TIMER_PSC_RELOAD_NOW == pscreload) {
        TIMER_SWEVG(timer_periph) |= TIMER_SWEVG_UPG;
    }
}

void timer_repetition_value_config(uint32_t timer_periph, uint32_t repetition)
{
    TIMER_CREP(timer_periph) = repetition;
}

void timer_autoreload_value_config(uint32_t timer_periph, uint32_t autoreload)
{
    TIMER_CAR(timer_periph) = autoreload;
}

void timer_counter_value_config(uint32_t timer_periph, uint32_t counter)
{
    TIMER_CNT(timer_periph) = counter;
}

uint32_t timer_counter_read(uint32_t timer_periph)
{
    return TIMER_CNT(timer_periph);
}

uint16_t timer_prescaler_read(uint32_t timer_periph)
{
    return (uint16_t)TIMER_PSC(timer_periph);
}

void timer_single_pulse_mode_config(uint32_t timer_periph, uint32_t spmode)
{
    if (TIMER_SP_MODE_SINGLE == spmode) {
        TIMER_CTL0(timer_periph) |= TIMER_CTL0_SPM;
    } else if (TIMER_SP_MODE_REPETITIVE == spmode) {
        TIMER_CTL0(timer_periph) &= ~TIMER_CTL0_SPM;
    }
}

void timer_update_source_config(uint32_t timer_periph, uint32_t update)
{
    if (TIMER_UPDATE_SRC_REGULAR == update) {
        TIMER_CTL0(timer_periph) |= TIMER_CTL0_UPS;
    } else if (TIMER_UPDATE_SRC_GLOBAL == update) {
        TIMER_CTL0(timer_periph) &= ~TIMER_CTL0_UPS;
    }
}

void timer_interrupt_enable(uint32_t timer_periph, uint32_t interrupt)
{
    TIMER_DMAINTEN(timer_periph) |= interrupt;
}

void timer_interrupt_disable(uint32_t timer_periph, uint32_t interrupt)
{
    TIMER_DMAINTEN(timer_periph) &= ~interrupt;
}

FlagStatus timer_interrupt_flag_get(uint32_t timer_periph, uint32_t interrupt)
{
    uint32_t enabled = TIMER_DMAINTEN(timer_periph) & interrupt;
    uint32_t flagged = TIMER_INTF(timer_periph) & interrupt;

    return (0U != flagged && 0U != enabled) ? SET : RESET;
}

void timer_interrupt_flag_clear(uint32_t timer_periph, uint32_t interrupt)
{
    TIMER_INTF(timer_periph) = ~interrupt;
}

FlagStatus timer_flag_get(uint32_t timer_periph, uint32_t flag)
{
    return (0U != (TIMER_INTF(timer_periph) & flag)) ? SET : RESET;
}

void timer_flag_clear(uint32_t timer_periph, uint32_t flag)
{
    TIMER_INTF(timer_periph) = ~flag;
}

void timer_dma_enable(uint32_t timer_periph, uint32_t dma)
{
    TIMER_DMAINTEN(timer_periph) |= dma;
}

void timer_dma_disable(uint32_t timer_periph, uint32_t dma)
{
    TIMER_DMAINTEN(timer_periph) &= ~dma;
}

void timer_channel_dma_request_source_select(uint32_t timer_periph, uint32_t dma_request)
{
    if (TIMER_DMAREQUEST_UPDATEEVENT == dma_request) {
        TIMER_CTL1(timer_periph) |= TIMER_CTL1_DMAS;
    } else if (TIMER_DMAREQUEST_CHANNELEVENT == dma_request) {
        TIMER_CTL1(timer_periph) &= ~TIMER_CTL1_DMAS;
    }
}

void timer_dma_transfer_config(uint32_t timer_periph, uint32_t dma_baseaddr, uint32_t dma_lenth)
{
    TIMER_DMACFG(timer_periph) &= ~(TIMER_DMACFG_DMATA | TIMER_DMACFG_DMATC);
    TIMER_DMACFG(timer_periph) |= dma_baseaddr | dma_lenth;
}

void timer_event_software_generate(uint32_t timer_periph, uint32_t event)
{
    TIMER_SWEVG(timer_periph) |= event;
}

void timer_break_struct_para_init(timer_break_parameter_struct *breakpara)
{
    breakpara->runoffstate = 0U;
    breakpara->ideloffstate = 0U;
    breakpara->deadtime = 0U;
    breakpara->breakpolarity = 0U;
    breakpara->outputautostate = 0U;
    breakpara->protectmode = 0U;
    breakpara->breakstate = 0U;
}

void timer_break_config(uint32_t timer_periph, const timer_break_parameter_struct *breakpara)
{
    TIMER_CCHP(timer_periph) = (uint32_t)breakpara->runoffstate | breakpara->ideloffstate | breakpara->deadtime |
                               breakpara->breakpolarity | breakpara->outputautostate | breakpara->protectmode |
                               breakpara->breakstate;
}

void timer_break_enable(uint32_t timer_periph)
{
    TIMER_CCHP(timer_periph) |= TIMER_CCHP_BRKEN;
}

void timer_break_disable(uint32_t timer_periph)
{
    TIMER_CCHP(timer_periph) &= ~TIMER_CCHP_BRKEN;
}

void timer_automatic_output_enable(uint32_t timer_periph)
{
    TIMER_CCHP(timer_periph) |= TIMER_CCHP_OAEN;
}

void timer_automatic_output_disable(uint32_t timer_periph)
{
    TIMER_CCHP(timer_periph) &= ~TIMER_CCHP_OAEN;
}

void timer_primary_output_config(uint32_t timer_periph, uint32_t newvalue)
{
    if (ENABLE == newvalue) {
        TIMER_CCHP(timer_periph) |= TIMER_CCHP_POEN;
    } else {
        TIMER_CCHP(timer_periph) &= ~TIMER_CCHP_POEN;
    }
}

void timer_channel_control_shadow_config(uint32_t timer_periph, uint32_t newvalue)
{
    if (ENABLE == newvalue) {
        TIMER_CTL1(timer_periph) |= TIMER_CTL1_CCSE;
    } else {
        TIMER_CTL1(timer_periph) &= ~TIMER_CTL1_CCSE;
    }
}

void timer_channel_control_shadow_update_config(uint32_t timer_periph, uint32_t ccuctl)
{
    if (TIMER_UPDATECTL_CCU == ccuctl) {
        TIMER_CTL1(timer_periph) &= ~TIMER_CTL1_CCUC;
    } else if (TIMER_UPDATECTL_CCUTRI == ccuctl) {
        TIMER_CTL1(timer_periph) |= TIMER_CTL1_CCUC;
    }
}

void timer_channel_output_struct_para_init(timer_oc_parameter_struct *ocpara)
{
    ocpara->outputstate = 0U;
    ocpara->outputnstate = 0U;
    ocpara->ocpolarity = 0U;
    ocpara->ocnpolarity = 0U;
    ocpara->ocidlestate = 0U;
    ocpara->ocnidlestate = 0U;
}

/* CHCTL2 holds 4 bits per channel (enable, polarity, complementary enable and polarity), CTL1 2 idle bits per channel
 * from bit 8. Only timers 0 and 7 have the complementary and idle bits; channel 3 has no complementary output. */
void timer_channel_output_config(uint32_t timer_periph, uint32_t channel, const timer_oc_parameter_struct *ocpara)
{
    uint32_t en = 4U * channel;
    uint32_t ms = 8U * (channel & 1U);
    uint32_t iso = 2U * channel;

    if (channel > TIMER_CH_3) {
        return;
    }
    TIMER_CHCTL2(timer_periph) &= ~BIT(en);
    *timer_chctl(timer_periph, channel) &= ~(3U << ms);
    TIMER_CHCTL2(timer_periph) |= (uint32_t)ocpara->outputstate << en;
    TIMER_CHCTL2(timer_periph) &= ~BIT(en + 1U);
    TIMER_CHCTL2(timer_periph) |= (uint32_t)ocpara->ocpolarity << en;
    if (TIMER0 != timer_periph && TIMER7 != timer_periph) {
        return;
    }
    if (TIMER_CH_3 != channel) {
        TIMER_CHCTL2(timer_periph) &= ~BIT(en + 2U);
        TIMER_CHCTL2(timer_periph) |= (uint32_t)ocpara->outputnstate << en;
        TIMER_CHCTL2(timer_periph) &= ~BIT(en + 3U);
        TIMER_CHCTL2(timer_periph) |= (uint32_t)ocpara->ocnpolarity << en;
    }
    TIMER_CTL1(timer_periph) &= ~BIT(8U + iso);
    TIMER_CTL1(timer_periph) |= (uint32_t)ocpara->ocidlestate << iso;
    if (TIMER_CH_3 != channel) {
        TIMER_CTL1(timer_periph) &= ~BIT(9U + iso);
        TIMER_CTL1(timer_periph) |= (uint32_t)ocpara->ocnidlestate << iso;
    }
}

/* One field of a channel's CHCTL0/CHCTL1 byte: the mask is the channel-0 bits, channels 1 and 3 sit 8 bits higher. */
static void timer_channel_field_config(uint32_t timer_periph, uint32_t channel, uint32_t mask, uint32_t value)
{
    uint32_t ms = 8U * (channel & 1U);

    if (channel > TIMER_CH_3) {
        return;
    }
    *timer_chctl(timer_periph, channel) &= ~(mask << ms);
    *timer_chctl(timer_periph, channel) |= value << ms;
}

void timer_channel_output_mode_config(uint32_t timer_periph, uint32_t channel, uint32_t ocmode)
{
    timer_channel_field_config(timer_periph, channel, TIMER_CHCTL_COMCTL, ocmode);
}

void timer_channel_output_pulse_value_config(uint32_t timer_periph, uint32_t channel, uint32_t pulse)
{
    if (channel <= TIMER_CH_3) {
        REG32(timer_periph + 0x34U + 4U * channel) = pulse;
    }
}

void timer_channel_output_shadow_config(uint32_t timer_periph, uint32_t channel, uint32_t ocshadow)
{
    timer_channel_field_config(timer_periph, channel, TIMER_CHCTL_COMSEN, ocshadow);
}

void timer_channel_output_fast_config(uint32_t timer_periph, uint32_t channel, uint32_t ocfast)
{
    timer_channel_field_config(timer_periph, channel, TIMER_CHCTL_COMFEN, ocfast);
}

void timer_channel_output_clear_config(uint32_t timer_periph, uint32_t channel, uint32_t occlear)
{
    timer_channel_field_config(timer_periph, channel, TIMER_CHCTL_COMCEN, occlear);
}

void timer_channel_output_polarity_config(uint32_t timer_periph, uint32_t channel, uint32_t ocpolarity)
{
    if (channel > TIMER_CH_3) {
        return;
    }
    TIMER_CHCTL2(timer_periph) &= ~BIT(4U * channel + 1U);
    TIMER_CHCTL2(timer_periph) |= ocpolarity << (4U * channel);
}

void timer_channel_complementary_output_polarity_config(uint32_t timer_periph, uint32_t channel, uint32_t ocnpolarity)
{
    if (channel > TIMER_CH_2) {
        return;
    }
    TIMER_CHCTL2(timer_periph) &= ~BIT(4U * channel + 3U);
    TIMER_CHCTL2(timer_periph) |= ocnpolarity << (4U * channel);
}

void timer_channel_output_state_config(uint32_t timer_periph, uint32_t channel, uint32_t state)
{
    if (channel > TIMER_CH_3) {
        return;
    }
    TIMER_CHCTL2(timer_periph) &= ~BIT(4U * channel);
    TIMER_CHCTL2(timer_periph) |= state << (4U * channel);
}

void timer_channel_complementary_output_state_config(uint32_t timer_periph, uint32_t channel, uint32_t ocnstate)
{
    if (channel > TIMER_CH_2) {
        return;
    }
    TIMER_CHCTL2(timer_periph) &= ~BIT(4U * channel + 2U);
    TIMER_CHCTL2(timer_periph) |= ocnstate << (4U * channel);
}

void timer_channel_input_struct_para_init(timer_ic_parameter_struct *icpara)
{
    icpara->icpolarity = TIMER_IC_POLARITY_RISING;
    icpara->icselection = TIMER_IC_SELECTION_DIRECTTI;
    icpara->icprescaler = 0U;
    icpara->icfilter = 0U;
}

void timer_channel_input_capture_prescaler_config(uint32_t timer_periph, uint32_t channel, uint32_t prescaler)
{
    timer_channel_field_config(timer_periph, channel, TIMER_CHCTL_CAPPSC, prescaler);
}

/* The prescaler call comes for any channel, as stock's does (0x08024270). */
void timer_input_capture_config(uint32_t timer_periph, uint32_t channel, const timer_ic_parameter_struct *icpara)
{
    if (channel <= TIMER_CH_3) {
        timer_input_channel_config(timer_periph, channel, icpara->icpolarity, icpara->icselection, icpara->icfilter);
    }
    timer_channel_input_capture_prescaler_config(timer_periph, channel, icpara->icprescaler);
}

uint32_t timer_channel_capture_value_register_read(uint32_t timer_periph, uint32_t channel)
{
    return (channel <= TIMER_CH_3) ? REG32(timer_periph + 0x34U + 4U * channel) : 0U;
}

/* The given channel takes the parameters, the other one of channels 0-1 the opposite polarity and selection. */
void timer_input_pwm_capture_config(uint32_t timer_periph, uint32_t channel, const timer_ic_parameter_struct *icpwm)
{
    uint32_t given = (TIMER_CH_0 == channel) ? TIMER_CH_0 : TIMER_CH_1;
    uint32_t other = (TIMER_CH_0 == channel) ? TIMER_CH_1 : TIMER_CH_0;
    uint32_t icpolarity = (TIMER_IC_POLARITY_RISING == icpwm->icpolarity) ? TIMER_IC_POLARITY_FALLING
                                                                           : TIMER_IC_POLARITY_RISING;
    uint32_t icselection = (TIMER_IC_SELECTION_DIRECTTI == icpwm->icselection) ? TIMER_IC_SELECTION_INDIRECTTI
                                                                                : TIMER_IC_SELECTION_DIRECTTI;

    timer_input_channel_config(timer_periph, given, icpwm->icpolarity, icpwm->icselection, icpwm->icfilter);
    timer_channel_input_capture_prescaler_config(timer_periph, given, icpwm->icprescaler);
    timer_input_channel_config(timer_periph, other, icpolarity, icselection, icpwm->icfilter);
    timer_channel_input_capture_prescaler_config(timer_periph, other, icpwm->icprescaler);
}

void timer_hall_mode_config(uint32_t timer_periph, uint32_t hallmode)
{
    if (TIMER_HALLINTERFACE_ENABLE == hallmode) {
        TIMER_CTL1(timer_periph) |= TIMER_CTL1_TI0S;
    } else if (TIMER_HALLINTERFACE_DISABLE == hallmode) {
        TIMER_CTL1(timer_periph) &= ~TIMER_CTL1_TI0S;
    }
}

void timer_input_trigger_source_select(uint32_t timer_periph, uint32_t intrigger)
{
    TIMER_SMCFG(timer_periph) &= ~TIMER_SMCFG_TRGSEL;
    TIMER_SMCFG(timer_periph) |= intrigger;
}

void timer_master_output_trigger_source_select(uint32_t timer_periph, uint32_t outrigger)
{
    TIMER_CTL1(timer_periph) &= ~TIMER_CTL1_MMC;
    TIMER_CTL1(timer_periph) |= outrigger;
}

void timer_slave_mode_select(uint32_t timer_periph, uint32_t slavemode)
{
    TIMER_SMCFG(timer_periph) &= ~TIMER_SMCFG_SMC;
    TIMER_SMCFG(timer_periph) |= slavemode;
}

void timer_master_slave_mode_config(uint32_t timer_periph, uint32_t masterslave)
{
    if (TIMER_MASTER_SLAVE_MODE_ENABLE == masterslave) {
        TIMER_SMCFG(timer_periph) |= TIMER_SMCFG_MSM;
    } else if (TIMER_MASTER_SLAVE_MODE_DISABLE == masterslave) {
        TIMER_SMCFG(timer_periph) &= ~TIMER_SMCFG_MSM;
    }
}

void timer_external_trigger_config(uint32_t timer_periph, uint32_t extprescaler, uint32_t extpolarity,
                                   uint32_t extfilter)
{
    TIMER_SMCFG(timer_periph) &= ~(TIMER_SMCFG_ETP | TIMER_SMCFG_ETPSC | TIMER_SMCFG_ETFC);
    TIMER_SMCFG(timer_periph) |= extprescaler | extpolarity;
    TIMER_SMCFG(timer_periph) |= extfilter << 8;
}

/* Channels 0 and 1 become direct inputs with the given polarities. */
void timer_quadrature_decoder_mode_config(uint32_t timer_periph, uint32_t decomode, uint32_t ic0polarity,
                                          uint32_t ic1polarity)
{
    TIMER_SMCFG(timer_periph) &= ~TIMER_SMCFG_SMC;
    TIMER_SMCFG(timer_periph) |= decomode;
    TIMER_CHCTL0(timer_periph) &= ~(3U | (3U << 8));
    TIMER_CHCTL0(timer_periph) |= TIMER_IC_SELECTION_DIRECTTI | (TIMER_IC_SELECTION_DIRECTTI << 8);
    TIMER_CHCTL2(timer_periph) &= ~(BIT(1) | BIT(3));
    TIMER_CHCTL2(timer_periph) &= ~(BIT(5) | BIT(7));
    TIMER_CHCTL2(timer_periph) |= ic0polarity | (ic1polarity << 4);
}

void timer_internal_clock_config(uint32_t timer_periph)
{
    TIMER_SMCFG(timer_periph) &= ~TIMER_SMCFG_SMC;
}

void timer_internal_trigger_as_external_clock_config(uint32_t timer_periph, uint32_t intrigger)
{
    timer_input_trigger_source_select(timer_periph, intrigger);
    TIMER_SMCFG(timer_periph) &= ~TIMER_SMCFG_SMC;
    TIMER_SMCFG(timer_periph) |= TIMER_SLAVE_MODE_EXTERNAL0;
}

/* Trigger CI1FE1 takes its input from channel 1, any other from channel 0. */
void timer_external_trigger_as_external_clock_config(uint32_t timer_periph, uint32_t extrigger,
                                                     uint32_t extpolarity, uint32_t extfilter)
{
    uint32_t channel = (TIMER_SMCFG_TRGSEL_CI1FE1 == extrigger) ? TIMER_CH_1 : TIMER_CH_0;

    timer_input_channel_config(timer_periph, channel, extpolarity, TIMER_IC_SELECTION_DIRECTTI, extfilter);
    timer_input_trigger_source_select(timer_periph, extrigger);
    TIMER_SMCFG(timer_periph) &= ~TIMER_SMCFG_SMC;
    TIMER_SMCFG(timer_periph) |= TIMER_SLAVE_MODE_EXTERNAL0;
}

void timer_external_clock_mode0_config(uint32_t timer_periph, uint32_t extprescaler, uint32_t extpolarity,
                                       uint32_t extfilter)
{
    timer_external_trigger_config(timer_periph, extprescaler, extpolarity, extfilter);
    TIMER_SMCFG(timer_periph) &= ~(TIMER_SMCFG_SMC | TIMER_SMCFG_TRGSEL);
    TIMER_SMCFG(timer_periph) |= TIMER_SLAVE_MODE_EXTERNAL0 | TIMER_SMCFG_TRGSEL_ETIFP;
}

void timer_external_clock_mode1_config(uint32_t timer_periph, uint32_t extprescaler, uint32_t extpolarity,
                                       uint32_t extfilter)
{
    timer_external_trigger_config(timer_periph, extprescaler, extpolarity, extfilter);
    TIMER_SMCFG(timer_periph) |= TIMER_SMCFG_SMC1;
}

void timer_external_clock_mode1_disable(uint32_t timer_periph)
{
    TIMER_SMCFG(timer_periph) &= ~TIMER_SMCFG_SMC1;
}

void timer_write_chxval_register_config(uint32_t timer_periph, uint32_t ccsel)
{
    if (TIMER_CHVSEL_ENABLE == ccsel) {
        TIMER_CFG(timer_periph) |= TIMER_CFG_CHVSEL;
    } else if (TIMER_CHVSEL_DISABLE == ccsel) {
        TIMER_CFG(timer_periph) &= ~TIMER_CFG_CHVSEL;
    }
}

void timer_output_value_selection_config(uint32_t timer_periph, uint32_t outsel)
{
    if (TIMER_OUTSEL_ENABLE == outsel) {
        TIMER_CFG(timer_periph) |= TIMER_CFG_OUTSEL;
    } else if (TIMER_OUTSEL_DISABLE == outsel) {
        TIMER_CFG(timer_periph) &= ~TIMER_CFG_OUTSEL;
    }
}
