/* mot_023 0x425e, HAL slot +0xd0: busy-waits n microseconds on the core's timer. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

/* Bits of the timer's control and status registers. It loads the compare value and counts down to 0. */
enum { RUNNING = 1 << 0, COUNT_DOWN = 1 << 4, LOAD_COMPARE = 1 << 5, ELAPSED = 1 << 0 };

void mcu_delay_us(Mcu *self, uint32_t n)
{
    SysTick->SR &= ~ELAPSED;
    /* 32 bits, before it goes into the 64-bit compare register. */
    uint32_t ticks = n * self->ticks_per_us;

    SysTick->CMP = ticks;
    /* Stock sets the direction in a write of its own, before the start. */
    SysTick->CTLR |= COUNT_DOWN;
    SysTick->CTLR |= LOAD_COMPARE | RUNNING;
    while (!(SysTick->SR & ELAPSED)) {
    }
    SysTick->CTLR &= ~RUNNING;
}
