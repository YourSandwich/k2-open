/* CFS Pro main board: clock ticks, watchdog and reset, and the threads the program starts. GPLv3. */
#ifndef CFS_PRO_BOARD_H
#define CFS_PRO_BOARD_H

#include "hal.h"
#include <rthw.h>

void systick_init(void);
void rt_hw_us_delay(rt_uint32_t us);
/* Whether at least `ticks` lie between start and now. */
uint8_t tick_elapsed(rt_tick_t now, rt_tick_t start, rt_tick_t ticks);
void watchdog_init(void);
void watchdog_feed(void);
void system_reset(void);

int rtthread_startup(void);
void os_application_init(void);
void api_motor_thread_init(void);
void api_preload_thread_init(void);
void api_heat_thread_init(void);
void api_test_thread_init(void);
void comm_thread_init(void);
void ind_thread_init(void);

#endif
