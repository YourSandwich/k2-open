/* const_check's acceptance-rule fixtures: C for stock's exti_event_disable, adc_deinit (its ADC0 case only) and
 * nvic_irq_disable, each loading whole a constant stock's code forms another way (R-a, R-neg, R-addimm). */
#include <stdint.h>

void rcu_periph_reset_enable(uint32_t periph_reset);
void rcu_periph_reset_disable(uint32_t periph_reset);

void selftest_0802368e(uint32_t linex)
{
    *(volatile uint32_t *)0x40010404u &= ~linex;
}

void selftest_080228a4(uint32_t adc_periph)
{
    if (adc_periph != 0x40012400u)
        return;
    rcu_periph_reset_enable(0x309u);
    rcu_periph_reset_disable(0x309u);
}

void selftest_080239ee(uint32_t irq)
{
    ((volatile uint32_t *)0xe000e180u)[irq >> 5] = 1u << (irq & 31u);
}

static void selftest_named_helper(void)
{
}

void selftest_0802368e_named(uint32_t linex)
{
    volatile uint32_t keep = 0x12345678u;
    void (*volatile helper)(void) = selftest_named_helper;

    (void)keep;
    (void)helper;
    *(volatile uint32_t *)0x40010404U &= ~linex;
}
