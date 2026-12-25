/* RFID board reference: the timer driver calls the image makes (0x08006850-0x08006f64). Follows GigaDevice's GD32E23x
 * firmware library, Copyright (c) 2020, GigaDevice Semiconductor Inc. (BSD, firmware/LICENSE.gigadevice), as far as the
 * image's code allows. GPLv3. */
#include "rfd0.h"

void timer_auto_reload_shadow_enable(uint32_t timer_periph)
{
    TIMER_CTL0(timer_periph) |= BIT(7);
}

/* Channel enable, polarity and idle state per channel; the complementary outputs only on the timers that have them. */
void timer_channel_output_config(uint32_t timer_periph, uint16_t channel, timer_oc_parameter_struct *ocpara)
{
    switch (channel) {
    case TIMER_CH_0:
        TIMER_CHCTL2(timer_periph) &= (~(uint32_t)BIT(0));
        TIMER_CHCTL0(timer_periph) &= ~(uint32_t)3U;
        TIMER_CHCTL2(timer_periph) |= (uint32_t)ocpara->outputstate;
        TIMER_CHCTL2(timer_periph) &= (~(uint32_t)BIT(1));
        TIMER_CHCTL2(timer_periph) |= (uint32_t)ocpara->ocpolarity;
        if ((TIMER0 == timer_periph) || (TIMER14 == timer_periph) || (TIMER15 == timer_periph) ||
            (TIMER16 == timer_periph)) {
            TIMER_CHCTL2(timer_periph) &= (~(uint32_t)BIT(2));
            TIMER_CHCTL2(timer_periph) |= (uint32_t)ocpara->outputnstate;
            TIMER_CHCTL2(timer_periph) &= (~(uint32_t)BIT(3));
            TIMER_CHCTL2(timer_periph) |= (uint32_t)ocpara->ocnpolarity;
            TIMER_CTL1(timer_periph) &= (~(uint32_t)BIT(8));
            TIMER_CTL1(timer_periph) |= (uint32_t)ocpara->ocidlestate;
            TIMER_CTL1(timer_periph) &= (~(uint32_t)BIT(9));
            TIMER_CTL1(timer_periph) |= (uint32_t)ocpara->ocnidlestate;
        }
        break;
    case TIMER_CH_1:
        TIMER_CHCTL2(timer_periph) &= (~(uint32_t)BIT(4));
        TIMER_CHCTL0(timer_periph) &= ~(uint32_t)(3U << 8);
        TIMER_CHCTL2(timer_periph) |= (uint32_t)((uint32_t)ocpara->outputstate << 4U);
        TIMER_CHCTL2(timer_periph) &= (~(uint32_t)BIT(5));
        TIMER_CHCTL2(timer_periph) |= (uint32_t)((uint32_t)ocpara->ocpolarity << 4U);
        if (TIMER0 == timer_periph) {
            TIMER_CHCTL2(timer_periph) &= (~(uint32_t)BIT(6));
            TIMER_CHCTL2(timer_periph) |= (uint32_t)((uint32_t)ocpara->outputnstate << 4U);
            TIMER_CHCTL2(timer_periph) &= (~(uint32_t)BIT(7));
            TIMER_CHCTL2(timer_periph) |= (uint32_t)((uint32_t)ocpara->ocnpolarity << 4U);
            TIMER_CTL1(timer_periph) &= (~(uint32_t)BIT(10));
            TIMER_CTL1(timer_periph) |= (uint32_t)((uint32_t)ocpara->ocidlestate << 2U);
            TIMER_CTL1(timer_periph) &= (~(uint32_t)BIT(11));
            TIMER_CTL1(timer_periph) |= (uint32_t)((uint32_t)ocpara->ocnidlestate << 2U);
        }
        if (TIMER14 == timer_periph) {
            TIMER_CTL1(timer_periph) &= (~(uint32_t)BIT(10));
            TIMER_CTL1(timer_periph) |= (uint32_t)((uint32_t)ocpara->ocidlestate << 2U);
        }
        break;
    case TIMER_CH_2:
        TIMER_CHCTL2(timer_periph) &= (~(uint32_t)BIT(8));
        TIMER_CHCTL1(timer_periph) &= ~(uint32_t)3U;
        TIMER_CHCTL2(timer_periph) |= (uint32_t)((uint32_t)ocpara->outputstate << 8U);
        TIMER_CHCTL2(timer_periph) &= (~(uint32_t)BIT(9));
        TIMER_CHCTL2(timer_periph) |= (uint32_t)((uint32_t)ocpara->ocpolarity << 8U);
        if (TIMER0 == timer_periph) {
            TIMER_CHCTL2(timer_periph) &= (~(uint32_t)BIT(10));
            TIMER_CHCTL2(timer_periph) |= (uint32_t)((uint32_t)ocpara->outputnstate << 8U);
            TIMER_CHCTL2(timer_periph) &= (~(uint32_t)BIT(11));
            TIMER_CHCTL2(timer_periph) |= (uint32_t)((uint32_t)ocpara->ocnpolarity << 8U);
            TIMER_CTL1(timer_periph) &= (~(uint32_t)BIT(12));
            TIMER_CTL1(timer_periph) |= (uint32_t)((uint32_t)ocpara->ocidlestate << 4U);
            TIMER_CTL1(timer_periph) &= (~(uint32_t)BIT(13));
            TIMER_CTL1(timer_periph) |= (uint32_t)((uint32_t)ocpara->ocnidlestate << 4U);
        }
        break;
    case TIMER_CH_3:
        TIMER_CHCTL2(timer_periph) &= (~(uint32_t)BIT(12));
        TIMER_CHCTL1(timer_periph) &= ~(uint32_t)(3U << 8);
        TIMER_CHCTL2(timer_periph) |= (uint32_t)((uint32_t)ocpara->outputstate << 12U);
        TIMER_CHCTL2(timer_periph) &= (~(uint32_t)BIT(13));
        TIMER_CHCTL2(timer_periph) |= (uint32_t)((uint32_t)ocpara->ocpolarity << 12U);
        if (TIMER0 == timer_periph) {
            TIMER_CTL1(timer_periph) &= (~(uint32_t)BIT(14));
            TIMER_CTL1(timer_periph) |= (uint32_t)((uint32_t)ocpara->ocidlestate << 6U);
        }
        break;
    default:
        break;
    }
}

void timer_channel_output_mode_config(uint32_t timer_periph, uint16_t channel, uint16_t ocmode)
{
    switch (channel) {
    case TIMER_CH_0:
        TIMER_CHCTL0(timer_periph) &= (~(uint32_t)(7U << 4));
        TIMER_CHCTL0(timer_periph) |= (uint32_t)ocmode;
        break;
    case TIMER_CH_1:
        TIMER_CHCTL0(timer_periph) &= (~(uint32_t)(7U << 12));
        TIMER_CHCTL0(timer_periph) |= (uint32_t)((uint32_t)ocmode << 8U);
        break;
    case TIMER_CH_2:
        TIMER_CHCTL1(timer_periph) &= (~(uint32_t)(7U << 4));
        TIMER_CHCTL1(timer_periph) |= (uint32_t)ocmode;
        break;
    case TIMER_CH_3:
        TIMER_CHCTL1(timer_periph) &= (~(uint32_t)(7U << 12));
        TIMER_CHCTL1(timer_periph) |= (uint32_t)((uint32_t)ocmode << 8U);
        break;
    default:
        break;
    }
}

void timer_channel_output_pulse_value_config(uint32_t timer_periph, uint16_t channel, uint32_t pulse)
{
    switch (channel) {
    case TIMER_CH_0:
        TIMER_CH0CV(timer_periph) = (uint32_t)pulse;
        break;
    case TIMER_CH_1:
        TIMER_CH1CV(timer_periph) = (uint32_t)pulse;
        break;
    case TIMER_CH_2:
        TIMER_CH2CV(timer_periph) = (uint32_t)pulse;
        break;
    case TIMER_CH_3:
        TIMER_CH3CV(timer_periph) = (uint32_t)pulse;
        break;
    default:
        break;
    }
}

void timer_channel_output_shadow_config(uint32_t timer_periph, uint16_t channel, uint16_t ocshadow)
{
    switch (channel) {
    case TIMER_CH_0:
        TIMER_CHCTL0(timer_periph) &= (~(uint32_t)BIT(3));
        TIMER_CHCTL0(timer_periph) |= (uint32_t)ocshadow;
        break;
    case TIMER_CH_1:
        TIMER_CHCTL0(timer_periph) &= (~(uint32_t)BIT(11));
        TIMER_CHCTL0(timer_periph) |= (uint32_t)((uint32_t)ocshadow << 8U);
        break;
    case TIMER_CH_2:
        TIMER_CHCTL1(timer_periph) &= (~(uint32_t)BIT(3));
        TIMER_CHCTL1(timer_periph) |= (uint32_t)ocshadow;
        break;
    case TIMER_CH_3:
        TIMER_CHCTL1(timer_periph) &= (~(uint32_t)BIT(11));
        TIMER_CHCTL1(timer_periph) |= (uint32_t)((uint32_t)ocshadow << 8U);
        break;
    default:
        break;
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

void timer_deinit(uint32_t timer_periph)
{
    switch (timer_periph) {
    case TIMER0:
        rcu_periph_reset_enable(RCU_TIMER0RST);
        rcu_periph_reset_disable(RCU_TIMER0RST);
        break;
    case TIMER2:
        rcu_periph_reset_enable(RCU_TIMER2RST);
        rcu_periph_reset_disable(RCU_TIMER2RST);
        break;
    case TIMER5:
        rcu_periph_reset_enable(RCU_TIMER5RST);
        rcu_periph_reset_disable(RCU_TIMER5RST);
        break;
    case TIMER13:
        rcu_periph_reset_enable(RCU_TIMER13RST);
        rcu_periph_reset_disable(RCU_TIMER13RST);
        break;
    case TIMER14:
        rcu_periph_reset_enable(RCU_TIMER14RST);
        rcu_periph_reset_disable(RCU_TIMER14RST);
        break;
    case TIMER15:
        rcu_periph_reset_enable(RCU_TIMER15RST);
        rcu_periph_reset_disable(RCU_TIMER15RST);
        break;
    case TIMER16:
        rcu_periph_reset_enable(RCU_TIMER16RST);
        rcu_periph_reset_disable(RCU_TIMER16RST);
        break;
    default:
        break;
    }
}

void timer_enable(uint32_t timer_periph)
{
    TIMER_CTL0(timer_periph) |= (uint32_t)BIT(0);
}

void timer_init(uint32_t timer_periph, timer_parameter_struct *initpara)
{
    TIMER_PSC(timer_periph) = (uint16_t)initpara->prescaler;
    if ((TIMER0 == timer_periph) || (TIMER2 == timer_periph)) {
        TIMER_CTL0(timer_periph) &= (~(uint32_t)(BIT(4) | (3U << 5)));
        TIMER_CTL0(timer_periph) |= (uint32_t)initpara->alignedmode;
        TIMER_CTL0(timer_periph) |= (uint32_t)initpara->counterdirection;
    }
    TIMER_CAR(timer_periph) = (uint32_t)initpara->period;
    if ((TIMER0 == timer_periph) || (TIMER2 == timer_periph) || (TIMER13 == timer_periph) ||
        (TIMER14 == timer_periph) || (TIMER15 == timer_periph) || (TIMER16 == timer_periph)) {
        TIMER_CTL0(timer_periph) &= (~(uint32_t)(3U << 8));
        TIMER_CTL0(timer_periph) |= (uint32_t)initpara->clockdivision;
    }
    if ((TIMER0 == timer_periph) || (TIMER14 == timer_periph) || (TIMER15 == timer_periph) ||
        (TIMER16 == timer_periph)) {
        TIMER_CREP(timer_periph) = (uint32_t)initpara->repetitioncounter;
    }
    TIMER_SWEVG(timer_periph) |= (uint32_t)BIT(0);
}

void timer_interrupt_enable(uint32_t timer_periph, uint32_t interrupt)
{
    TIMER_DMAINTEN(timer_periph) |= (uint32_t)interrupt;
}

void timer_interrupt_flag_clear(uint32_t timer_periph, uint32_t interrupt)
{
    TIMER_INTF(timer_periph) = (~(uint32_t)interrupt);
}

FlagStatus timer_interrupt_flag_get(uint32_t timer_periph, uint32_t interrupt)
{
    uint32_t val;

    val = (TIMER_DMAINTEN(timer_periph) & interrupt);
    if ((RESET != (TIMER_INTF(timer_periph) & interrupt)) && (RESET != val)) {
        return SET;
    } else {
        return RESET;
    }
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
