/* RFID board reference: PA7 as TIMER2 channel 1 PWM, 1 MHz / 251, about 4 kHz (0x080044e8-0x08004540); *I:* a
 * beeper, started at half duty and silenced at once by system_init. GPLv3. */
#include "app.h"
#include "rfd0.h"

void beep_gpio_init(void)
{
    rcu_periph_clock_enable(RCU_GPIOA);
    gpio_mode_set(GPIOA, GPIO_MODE_AF, GPIO_PUPD_NONE, GPIO_PIN_7);
    gpio_output_options_set(GPIOA, GPIO_OTYPE_PP, GPIO_OSPEED_3, GPIO_PIN_7);
    gpio_af_set(GPIOA, GPIO_AF_1, GPIO_PIN_7);
}

void beep_init(void)
{
    beep_gpio_init();
    beep_timer_init();
}

void beep_off(void)
{
    timer_channel_output_pulse_value_config(TIMER2, TIMER_CH_1, 0);
}

void beep_timer_init(void)
{
    timer_oc_parameter_struct oc;
    timer_parameter_struct timer_initpara;

    rcu_periph_clock_enable(RCU_TIMER2);
    timer_deinit(TIMER2);
    timer_struct_para_init(&timer_initpara);
    timer_initpara.prescaler = 71;
    timer_initpara.alignedmode = 0;
    timer_initpara.counterdirection = 0;
    timer_initpara.period = 250;
    timer_initpara.clockdivision = 0;
    timer_initpara.repetitioncounter = 0;
    timer_init(TIMER2, &timer_initpara);
    timer_channel_output_struct_para_init(&oc);
    oc.outputstate = 1;
    oc.outputnstate = 0;
    oc.ocpolarity = 0;
    oc.ocnpolarity = 0;
    oc.ocidlestate = 0;
    oc.ocnidlestate = 0;
    timer_channel_output_config(TIMER2, TIMER_CH_1, &oc);
    timer_channel_output_pulse_value_config(TIMER2, TIMER_CH_1, 125);
    timer_channel_output_mode_config(TIMER2, TIMER_CH_1, TIMER_OC_MODE_PWM0);
    timer_channel_output_shadow_config(TIMER2, TIMER_CH_1, 0);
    timer_auto_reload_shadow_enable(TIMER2);
    timer_enable(TIMER2);
}
