/* CFS Pro main board: the switches of the two filament buffers, 0x0800cadc-0x0800cc73 of cfs6_236. The big buffer lies
 * between the box and the printer, the small one between a feeder and the hub. GPLv3. */
#include "app.h"

#define EMPTY_PIN 54
#define FULL_PIN 71
#define TIGHT_PIN 50
#define LOOSE_PIN 51
#define TRIES 50

static struct rt_semaphore buffer_sem;

static void tight_changed(void *arg)
{
}

static void full_changed(void *arg)
{
    box_mode_get();
}

static void empty_changed(void *arg)
{
    if (box_printing_get())
        rt_sem_release(&buffer_sem);
}

static void loose_changed(void *arg)
{
}

void buffer_irq_enable(void)
{
    rt_enter_critical();
    pin_irq_enable(EMPTY_PIN, PIN_FALLING);
    rt_exit_critical();
}

uint8_t buffer_read(void)
{
    uint8_t state = rt_pin_read(EMPTY_PIN) == 0 ? BUFFER_EMPTY : 0;

    state += rt_pin_read(FULL_PIN) == 0 ? BUFFER_FULL : 0;
    return state;
}

/* The state two readings 10 ms apart agree on; the last one when they never do. */
uint8_t buffer_get(void)
{
    uint8_t last;
    uint8_t state = buffer_read();
    uint16_t tries = TRIES;

    do {
        rt_thread_mdelay(10);
        last = state;
        state = buffer_read();
    } while (last != state && --tries);
    return state;
}

uint8_t slack_read(void)
{
    uint8_t state = rt_pin_read(TIGHT_PIN) == 0 ? SLACK_TIGHT : 0;

    state += rt_pin_read(LOOSE_PIN) == 0 ? SLACK_LOOSE : 0;
    return state;
}

uint8_t slack_get(void)
{
    uint8_t last;
    uint8_t state = slack_read();
    uint16_t tries = TRIES;

    do {
        rt_thread_mdelay(10);
        last = state;
        state = slack_read();
    } while (last != state && --tries);
    return state;
}

void buffer_init(void)
{
    rt_sem_init(&buffer_sem, "buffer", 0, RT_IPC_FLAG_PRIO);
    rt_pin_mode(EMPTY_PIN, PIN_PULL_UP);
    rt_pin_mode(FULL_PIN, PIN_PULL_UP);
    rt_pin_mode(TIGHT_PIN, PIN_PULL_UP);
    rt_pin_mode(LOOSE_PIN, PIN_PULL_UP);
    pin_irq_attach(EMPTY_PIN, empty_changed, RT_NULL);
    pin_irq_disable(EMPTY_PIN);
    pin_irq_attach(FULL_PIN, full_changed, RT_NULL);
    pin_irq_disable(FULL_PIN);
    pin_irq_attach(TIGHT_PIN, tight_changed, RT_NULL);
    pin_irq_disable(TIGHT_PIN);
    pin_irq_attach(LOOSE_PIN, loose_changed, RT_NULL);
    pin_irq_disable(LOOSE_PIN);
    slack_get();
    if (buffer_get() == (BUFFER_EMPTY | BUFFER_FULL))
        box_flags.buffer = 1;
    buffer_irq_enable();
}

/* Whether the buffer ran empty since the last call. */
uint8_t buffer_ran_empty(void)
{
    if (rt_sem_take(&buffer_sem, 0) != RT_EOK)
        return 0;
    while (rt_sem_take(&buffer_sem, 0) == RT_EOK)
        ;
    return 1;
}
