/* Stock's board layer over upstream's kernel: start of clocks, tick, heap and console (0x0801a886-0x0801a923). GPLv3. */
#include <rthw.h>
#include <rtthread.h>
#include <rtdevice.h>
#include <board.h>

#define RAM_END 0x20010000U

/* Stock's own object table (0x20000aa8) and driver tables give these sizes; app code embeds the objects. */
_Static_assert(sizeof(struct rt_thread) == 0x8c, "struct rt_thread is not stock's");
_Static_assert(sizeof(struct rt_semaphore) == 0x20, "struct rt_semaphore is not stock's");
_Static_assert(sizeof(struct rt_mutex) == 0x2c, "struct rt_mutex is not stock's");
_Static_assert(sizeof(struct rt_event) == 0x20, "struct rt_event is not stock's");
_Static_assert(sizeof(struct rt_mailbox) == 0x30, "struct rt_mailbox is not stock's");
_Static_assert(sizeof(struct rt_messagequeue) == 0x3c, "struct rt_messagequeue is not stock's");
_Static_assert(sizeof(struct rt_device) == 0x40, "struct rt_device is not stock's");
_Static_assert(sizeof(struct rt_timer) == 0x2c, "struct rt_timer is not stock's");
_Static_assert(sizeof(struct rt_memory) == 0x28, "struct rt_memory is not stock's");
_Static_assert(sizeof(struct rt_serial_device) == 0x5c, "struct rt_serial_device is not stock's");

extern const uint32_t vector_table[];
extern char heap_start[];

int rtt_console_init(void);

void SysTick_Handler(void)
{
    rt_interrupt_enter();
    rt_tick_increase();
    rt_interrupt_leave();
}

/* SysTick_Config sets the tick's priority to 15 and stock then lowers the number to 2. */
void rt_hw_board_init(void)
{
    SCB->VTOR = (uint32_t)vector_table;
    SysTick_Config(SystemCoreClock / RT_TICK_PER_SECOND);
    NVIC_SetPriority(SysTick_IRQn, 2);
    rt_components_board_init();
    rtt_console_init();
    rt_console_set_device(RT_CONSOLE_DEVICE_NAME);
    rt_system_heap_init(heap_start, (void *)RAM_END);
}

/* Busy wait on SysTick's down counter, right only for us below one tick (0x0801a8fa). */
void rt_hw_us_delay(rt_uint32_t us)
{
    uint32_t start = SysTick->VAL;
    uint32_t wait = SystemCoreClock / 1000000U * us;
    uint32_t reload = SysTick->LOAD;
    uint32_t gone;

    do {
        uint32_t now = SysTick->VAL;

        gone = start > now ? start - now : start + reload - now;
    } while (gone < wait);
}
