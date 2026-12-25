/* CFS Pro main board: the kernel's configuration (RT-Thread nano 4.1.1), found by comparing the compiled kernel with
 * stock's bytes. Events, mailboxes, the heap and the kernel's
 * own console are off. GPLv3. */
#ifndef RT_CONFIG_H__
#define RT_CONFIG_H__

#define ARCH_ARM
#define ARCH_ARM_CORTEX_M
#define ARCH_ARM_CORTEX_M4
#define RT_ALIGN_SIZE 4
#define RT_NAME_MAX 8
#define RT_THREAD_PRIORITY_MAX 32
#define RT_TICK_PER_SECOND 1000
#define IDLE_THREAD_STACK_SIZE 128

#define RT_USING_SEMAPHORE
#define RT_USING_MUTEX
#define RT_USING_MESSAGEQUEUE
#define RT_USING_TIMER_SOFT 1
#define RT_TIMER_THREAD_PRIO 4
#define RT_TIMER_THREAD_STACK_SIZE 1024

#endif
