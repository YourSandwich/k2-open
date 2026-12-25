/* CFS Pro main board: PWM outputs of the timers, 0x0801529c-0x080154cf of cfs6_236. GPLv3. */
#include "gd32f30x.h"
#include "hal.h"

#define NS_PER_S 1000000000u
#define PERIOD_MIN 3

struct pwm_timer {
    uint32_t timer;
    uint16_t clock;
    uint32_t remap;
    uint8_t pins[4];
};

static const struct pwm_timer pwm_timers[8] = {
    {TIMER0, RCU_TIMER0, GPIO_TIMER0_FULL_REMAP, {73, 75, 77, 78}},
    {TIMER1, RCU_TIMER1, 0, {0, 1, 2, 3}},
    {TIMER2, RCU_TIMER2, GPIO_TIMER2_PARTIAL_REMAP, {20, 21, 16, 17}},
    {TIMER3, RCU_TIMER3, GPIO_TIMER3_REMAP, {60, 61, 62, 63}},
    {TIMER4, RCU_TIMER4, 0, {0, 1, 2, 3}},
    {TIMER5, RCU_TIMER5, 0, {0}},
    {TIMER6, RCU_TIMER6, 0, {0}},
    {TIMER7, RCU_TIMER7, 0, {38, 39, 40, 41}},
};

void pwm_deinit(uint8_t timer)
{
    if (timer < 8)
        timer_deinit(pwm_timers[timer].timer);
}

static void pwm_base_init(uint32_t periph, uint32_t period)
{
    timer_parameter_struct base;
    timer_break_parameter_struct brk;
    uint16_t prescaler;

    if (period) {
        period /= (uint16_t)(NS_PER_S / rcu_clock_freq_get(CK_SYS));
        prescaler = period / 65535 + 1;
        period /= prescaler;
    } else {
        prescaler = 1;
        period = 65535;
    }
    base.prescaler = prescaler - 1;
    base.alignedmode = TIMER_COUNTER_EDGE;
    base.counterdirection = TIMER_COUNTER_UP;
    base.clockdivision = TIMER_CKDIV_DIV1;
    base.repetitioncounter = 0;
    base.period = period;
    timer_init(periph, &base);
    if (periph == TIMER0 || periph == TIMER7) {
        timer_break_struct_para_init(&brk);
        brk.runoffstate = TIMER_ROS_STATE_ENABLE;
        brk.ideloffstate = TIMER_IOS_STATE_ENABLE;
        brk.outputautostate = TIMER_OUTAUTO_ENABLE;
        brk.breakstate = TIMER_BREAK_DISABLE;
        timer_break_config(periph, &brk);
        timer_primary_output_config(periph, ENABLE);
    }
    timer_enable(periph);
}

static void pwm_channel_init(uint32_t periph, uint16_t channel)
{
    timer_oc_parameter_struct output;

    output.outputstate = TIMER_CCX_ENABLE;
    output.outputnstate = TIMER_CCXN_DISABLE;
    output.ocpolarity = TIMER_OC_POLARITY_HIGH;
    output.ocnpolarity = TIMER_OCN_POLARITY_HIGH;
    output.ocidlestate = TIMER_OC_IDLE_STATE_LOW;
    output.ocnidlestate = TIMER_OCN_IDLE_STATE_LOW;
    timer_channel_output_config(periph, channel, &output);
    timer_channel_output_pulse_value_config(periph, channel, 0);
    timer_channel_output_mode_config(periph, channel, TIMER_OC_MODE_PWM0);
    timer_channel_output_shadow_config(periph, channel, TIMER_OC_SHADOW_DISABLE);
    timer_channel_output_state_config(periph, channel, TIMER_CCX_DISABLE);
    timer_channel_complementary_output_state_config(periph, channel, TIMER_CCXN_DISABLE);
}

void pwm_init(uint8_t timer, uint16_t channel, uint32_t period)
{
    uint32_t periph;
    uint32_t remap;
    uint8_t pin;

    if (timer > 7 || channel > 3)
        return;
    periph = pwm_timers[timer].timer;
    rcu_periph_clock_enable(pwm_timers[timer].clock);
    pin = pwm_timers[timer].pins[channel];
    remap = pwm_timers[timer].remap;
    rcu_periph_clock_enable(RCU_AF);
    rt_pin_mode(pin, PIN_ALT_OUTPUT);
    if (remap)
        gpio_pin_remap_config(remap, ENABLE);
    pwm_base_init(periph, period);
    pwm_channel_init(periph, channel);
}

void pwm_enable(uint8_t timer, uint16_t channel, uint8_t complementary, uint8_t on)
{
    uint32_t periph;

    if (timer > 7)
        return;
    periph = pwm_timers[timer].timer;
    if (!on) {
        timer_channel_output_state_config(periph, channel, TIMER_CCX_DISABLE);
        timer_channel_complementary_output_state_config(periph, channel, TIMER_CCXN_DISABLE);
        return;
    }
    if (complementary) {
        timer_channel_output_state_config(periph, channel, TIMER_CCX_DISABLE);
        timer_channel_complementary_output_state_config(periph, channel, TIMER_CCXN_ENABLE);
    } else {
        timer_channel_output_state_config(periph, channel, TIMER_CCX_ENABLE);
        timer_channel_complementary_output_state_config(periph, channel, TIMER_CCXN_DISABLE);
    }
    timer_primary_output_config(periph, ENABLE);
}

void pwm_set(uint8_t timer, uint16_t channel, uint32_t period, uint32_t pulse)
{
    uint32_t periph = pwm_timers[timer].timer;
    uint16_t tick = NS_PER_S / rcu_clock_freq_get(CK_SYS);
    uint16_t prescaler;

    period /= tick;
    prescaler = period / 65535 + 1;
    period /= prescaler;
    pulse = pulse / tick / prescaler;
    timer_prescaler_config(periph, prescaler - 1, TIMER_PSC_RELOAD_NOW);
    if (period < PERIOD_MIN)
        period = PERIOD_MIN;
    timer_autoreload_value_config(periph, period - 1);
    if (pulse > period)
        pulse = period;
    timer_channel_output_pulse_value_config(periph, channel, pulse);
    timer_counter_value_config(periph, 0);
    timer_event_software_generate(periph, TIMER_EVENT_SRC_UPG);
    if (periph == TIMER0 || periph == TIMER7)
        timer_primary_output_config(periph, ENABLE);
}
