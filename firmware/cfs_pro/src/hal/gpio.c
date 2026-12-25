/* CFS Pro main board: pins and their interrupts, 0x080140a0-0x080142ae of cfs6_236. GPLv3. */
#include "gd32f30x.h"
#include "hal.h"

#define PORT(pin) (GPIOA + 0x400U * ((pin) >> 4))
#define BIT_OF(pin) BIT((pin) & 0x0F)

struct pin_irq {
    void (*handler)(void *arg);
    void *arg;
    uint16_t pin;
    uint16_t edge;
};

/* The interrupt of each EXTI line and GigaDevice's value of each pin mode. */
static const int8_t exti_irqs[16] = {
    EXTI0_IRQn,     EXTI1_IRQn,     EXTI2_IRQn,     EXTI3_IRQn,     EXTI4_IRQn,     EXTI5_9_IRQn,
    EXTI5_9_IRQn,   EXTI5_9_IRQn,   EXTI5_9_IRQn,   EXTI5_9_IRQn,   EXTI10_15_IRQn, EXTI10_15_IRQn,
    EXTI10_15_IRQn, EXTI10_15_IRQn, EXTI10_15_IRQn, EXTI10_15_IRQn,
};
static const uint8_t gpio_modes[] = {
    GPIO_MODE_AIN,    GPIO_MODE_IN_FLOATING, GPIO_MODE_IPD,   GPIO_MODE_IPU,
    GPIO_MODE_OUT_OD, GPIO_MODE_OUT_PP,      GPIO_MODE_AF_OD, GPIO_MODE_AF_PP,
};
static struct pin_irq pin_irqs[16];

void exti_dispatch(uint8_t line)
{
    if (exti_interrupt_flag_get(BIT(line))) {
        if (pin_irqs[line].handler)
            pin_irqs[line].handler(pin_irqs[line].arg);
        exti_interrupt_flag_clear(BIT(line));
    }
}

void rt_pin_mode(uint8_t pin, uint8_t mode)
{
    RCU_APB2EN |= BIT((pin >> 4) + 2);
    gpio_init(PORT(pin), gpio_modes[mode], GPIO_OSPEED_10MHZ, BIT_OF(pin));
}

void rt_pin_write(uint8_t pin, uint8_t value)
{
    if (value)
        GPIO_BOP(PORT(pin)) = BIT_OF(pin);
    else
        GPIO_BC(PORT(pin)) = BIT_OF(pin);
}

void rt_pin_toggle(uint8_t pin)
{
    GPIO_OCTL(PORT(pin)) ^= BIT_OF(pin);
}

uint8_t rt_pin_read(uint8_t pin)
{
    uint32_t port = PORT(pin);
    uint32_t bit = BIT_OF(pin);

    return (GPIO_ISTAT(port) & bit) ? 1 : 0;
}

void pin_irq_enable(uint8_t pin, uint16_t edge)
{
    uint8_t port = pin >> 4;
    uint8_t line = pin & 0x0F;
    uint32_t bit = BIT(line);
    uint8_t trigger = EXTI_TRIG_NONE;

    pin_irqs[line].edge = edge;
    if ((uint8_t)(edge - 1) < EXTI_TRIG_NONE)
        trigger = (uint8_t)(edge - 1);
    rcu_periph_clock_enable(RCU_AF);
    nvic_irq_enable(exti_irqs[line], 3, 0);
    gpio_exti_source_select(port, line);
    exti_init(bit, EXTI_INTERRUPT, trigger);
    exti_interrupt_flag_clear(bit);
}

void pin_irq_disable(uint8_t pin)
{
    nvic_irq_disable(exti_irqs[pin & 0x0F]);
}

void pin_irq_attach(uint8_t pin, void (*handler)(void *), void *arg)
{
    pin_irqs[pin & 0x0F].pin = pin;
    pin_irqs[pin & 0x0F].handler = handler;
    pin_irqs[pin & 0x0F].arg = arg;
}

void EXTI0_IRQHandler(void)
{
    rt_interrupt_enter();
    exti_dispatch(0);
    rt_interrupt_leave();
}

void EXTI1_IRQHandler(void)
{
    rt_interrupt_enter();
    exti_dispatch(1);
    rt_interrupt_leave();
}

void EXTI2_IRQHandler(void)
{
    rt_interrupt_enter();
    exti_dispatch(2);
    rt_interrupt_leave();
}

void EXTI3_IRQHandler(void)
{
    rt_interrupt_enter();
    exti_dispatch(3);
    rt_interrupt_leave();
}

void EXTI4_IRQHandler(void)
{
    rt_interrupt_enter();
    exti_dispatch(4);
    rt_interrupt_leave();
}

void EXTI5_9_IRQHandler(void)
{
    rt_interrupt_enter();
    exti_dispatch(5);
    exti_dispatch(6);
    exti_dispatch(7);
    exti_dispatch(8);
    exti_dispatch(9);
    rt_interrupt_leave();
}

void EXTI10_15_IRQHandler(void)
{
    rt_interrupt_enter();
    exti_dispatch(10);
    exti_dispatch(11);
    exti_dispatch(12);
    exti_dispatch(13);
    exti_dispatch(14);
    exti_dispatch(15);
    rt_interrupt_leave();
}
