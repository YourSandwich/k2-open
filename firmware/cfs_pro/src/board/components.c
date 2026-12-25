/* CFS Pro main board: the kernel's start and the console command `stk_monitor`, how much of its stack each thread has
 * used, 0x08017624-0x0801776f of cfs6_236. GPLv3. */
#include "board.h"

#define STACK_FILL 0x23232323 /* rt_thread_init fills a new stack with '#' */

void stack_usage(struct rt_thread *thread, uint32_t *used, uint32_t *size, uint32_t *peak)
{
    uint8_t *base;
    uint8_t *sp;
    uint32_t i;

    if (!thread)
        return;
    base = (void *)thread->stack_addr;
    *size = thread->stack_size;
    if ((uint8_t *)thread->sp > (uint8_t *)base)
        *used = *size - ((uint8_t *)thread->sp - (uint8_t *)base);
    else
        *used = *size;
    for (i = 0; i < *size; i += 4) {
        if (*(uint32_t *)(base + i) != STACK_FILL)
            break;
    }
    *peak = *size - i;
    *peak = *peak >= *size ? *size : *peak;
}

/* RT-Thread's own calls set-up functions of the board here; this one starts the program's threads instead. */
int rtthread_startup(void)
{
    rt_hw_interrupt_disable();
    rt_system_timer_init();
    rt_system_scheduler_init();
    os_application_init();
    rt_system_timer_thread_init();
    rt_thread_idle_init();
    rt_system_scheduler_start();
    return 0;
}

void stack_print_all(void)
{
    struct rt_object_information *info;
    struct rt_list_node *node;
    struct rt_thread *thread;
    uint32_t used, size, peak;

    log_printf(0, "Thread Stack Information:\n");
    log_printf(0, "Name\t\t\tUsed\tSize\tPeak\tUsage%%\n");
    log_printf(0, "------------------------------------------------\n");
    info = rt_object_get_information(RT_Object_Class_Thread);
    for (node = info->object_list.next; node != &info->object_list; node = node->next) {
        thread = rt_list_entry(node, struct rt_thread, list);
        stack_usage(thread, &used, &size, &peak);
        log_printf(0, "%-8s\t%d\t%d\t%d\t%d%%\n", thread->name, used, size, peak, peak * 100 / size);
    }
}

static void stk_monitor(int argc, char **argv)
{
    rt_thread_t thread;
    uint32_t used, size, peak;

    if (argc == 1) {
        stack_print_all();
    } else if (argc == 2) {
        thread = rt_thread_find(argv[1]);
        if (thread) {
            stack_usage(thread, &used, &size, &peak);
            uint32_t percent = peak * 100 / size;
            log_printf(0, "Name\t\t\tUsed\tSize\tPeak\tUsage%%\n");
            log_printf(0, "%-8s %d\t%d\t%d\t%d%%\n", thread->name, used, size, peak, percent);
        } else {
            log_printf(0, "Error: Thread '%s' not found\n", argv[1]);
        }
    } else {
        log_printf(0, "Usage: stack_monitor [thread_name]\n");
    }
}
CONSOLE_COMMAND(stk_monitor, "print threads stack information");
