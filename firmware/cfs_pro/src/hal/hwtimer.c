/* CFS Pro main board: hw_timers with an interrupt and the console command `hwtimer`, 0x08014536-0x08014773 of cfs6_236.
 * Only the console uses them. GPLv3. */
#include "gd32f30x.h"
#include "hal.h"

struct timer_event {
    void (*handler)(void *arg);
    void *arg;
    uint32_t unused;
};

static const uint32_t hw_timers[] = {
    TIMER0, TIMER1, TIMER2, TIMER3, TIMER4,  TIMER5,  TIMER6,
    TIMER7, TIMER8, TIMER9, TIMER10, TIMER11, TIMER12, TIMER13,
};
static const int8_t timer_irqs[] = {
    TIMER0_UP_IRQn, TIMER1_IRQn, TIMER2_IRQn, TIMER3_IRQn, TIMER4_IRQn, TIMER5_IRQn, TIMER6_IRQn, TIMER7_UP_IRQn,
};
static const uint16_t timer_rcus[] = {
    RCU_TIMER0, RCU_TIMER1, RCU_TIMER2, RCU_TIMER3, RCU_TIMER4, RCU_TIMER5, RCU_TIMER6, RCU_TIMER7,
};
static struct timer_event timer_events[14];

static void hwtimer_tick(void *arg)
{
}

void hwtimer_dispatch(uint32_t id)
{
    rt_interrupt_enter();
    if (timer_events[id].handler)
        timer_events[id].handler(timer_events[id].arg);
    timer_flag_clear(hw_timers[id], TIMER_FLAG_UP);
    rt_interrupt_leave();
}

void hwtimer_init(uint32_t id)
{
    uint32_t timer = hw_timers[id];
    timer_parameter_struct init;

    rcu_periph_clock_enable(timer_rcus[id]);
    timer_internal_clock_config(timer);
    timer_struct_para_init(&init);
    timer_init(timer, &init);
}

void hwtimer_start(uint32_t id, uint32_t us, int mode)
{
    uint32_t timer = hw_timers[id];
    uint32_t clock;
    uint32_t ticks;
    uint16_t prescaler = 1;

    timer_disable(timer);
    timer_interrupt_disable(timer, TIMER_INT_UP);
    if (id == 0 || (id >= 7 && id <= 10)) {
        clock = rcu_clock_freq_get(CK_APB2);
        if (RCU_CFG0 & BIT(13))
            clock *= 2;
    } else {
        clock = rcu_clock_freq_get(CK_APB1);
        if (RCU_CFG0 & BIT(10))
            clock *= 2;
    }
    ticks = us * (clock / 1000000);
    while (ticks / prescaler > 65536)
        prescaler++;
    timer_counter_value_config(timer, 0);
    timer_autoreload_value_config(timer, ticks / prescaler - 1);
    timer_prescaler_config(timer, prescaler - 1, TIMER_PSC_RELOAD_NOW);
    if (mode == HWTIMER_ONCE)
        timer_single_pulse_mode_config(timer, TIMER_SP_MODE_SINGLE);
    else if (mode == HWTIMER_PERIODIC)
        timer_single_pulse_mode_config(timer, TIMER_SP_MODE_REPETITIVE);
    nvic_irq_enable(timer_irqs[id], 1, 0);
    timer_enable(timer);
    timer_interrupt_flag_clear(timer, TIMER_INT_FLAG_UP);
    timer_interrupt_enable(timer, TIMER_INT_UP);
}

void hwtimer_stop(uint32_t id)
{
    timer_disable(hw_timers[id]);
    timer_interrupt_disable(hw_timers[id], TIMER_INT_UP);
}

static int hwtimer(int argc, char **argv)
{
    uint32_t id;

    if (argc > 2) {
        if (strcmp(argv[1], "init") == 0) {
            id = atoi(argv[2]);
            if (id < 8) {
                hwtimer_init(id);
                timer_events[id].handler = hwtimer_tick;
                timer_events[id].arg = RT_NULL;
            }
        } else if (strcmp(argv[1], "start") == 0) {
            id = atoi(argv[2]);
            if (id < 8)
                hwtimer_start(id, 1000000, HWTIMER_PERIODIC);
        } else if (strcmp(argv[1], "stop") == 0) {
            id = atoi(argv[2]);
            if (id < 8)
                hwtimer_stop(id);
        }
    }
    log_printf(0, "Usage: \n");
    log_printf(0, "hwtimer <init> <id>  --init\n");
    log_printf(0, "hwtimer <start> <id> --start\n");
    log_printf(0, "hwtimer <stop> <id>  --stop\n");
    log_printf(0, "    <id> range: 0 - 7\n");
    return 0;
}
CONSOLE_COMMAND(hwtimer, "hwtimer [init/start/stop] [id]");

void TIMER3_IRQHandler(void)
{
    hwtimer_dispatch(3);
}

void TIMER4_IRQHandler(void)
{
    hwtimer_dispatch(4);
}

void TIMER5_IRQHandler(void)
{
    hwtimer_dispatch(5);
}

void TIMER6_IRQHandler(void)
{
    hwtimer_dispatch(6);
}
