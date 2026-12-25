/* CFS Pro main board: tick, short delays and the watchdog, 0x080177d4-0x08017867 of cfs6_236. GPLv3. */
#include "board.h"
#include "gd32f30x.h"

void systick_init(void)
{
    if (SysTick_Config(SystemCoreClock / RT_TICK_PER_SECOND)) {
        while (1)
            ;
    }
    NVIC_SetPriority(SysTick_IRQn, 0);
}

static uint32_t counts_since(uint32_t start, uint32_t reload)
{
    uint32_t now = SysTick->VAL;

    return now < start ? start - now : reload + start - now;
}

void rt_hw_us_delay(rt_uint32_t us)
{
    uint32_t start = SysTick->VAL;
    uint32_t reload = SysTick->LOAD;
    uint32_t wanted = SystemCoreClock / 1000000 * us;

    while (counts_since(start, reload) < wanted)
        ;
}

uint8_t tick_elapsed(rt_tick_t now, rt_tick_t start, rt_tick_t ticks)
{
    return now - start >= ticks;
}

/* 3750 counts of 40 kHz / 256: 24 s. */
void watchdog_init(void)
{
    fwdgt_config(3750, FWDGT_PSC_DIV256);
    fwdgt_enable();
}

void watchdog_feed(void)
{
    fwdgt_counter_reload();
}
