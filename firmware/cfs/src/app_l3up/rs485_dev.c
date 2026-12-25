/* cfs0 app: the rs485 device's start: found by the name g_rs485_name holds into g_rs485_device, initialised and
 * opened, each step logged in RT-Thread's LOG_I and LOG_E form with the tag RS485. */
#include "app_l3up.h"

#define RS485_OPEN_FLAGS 0x600
/* RT-Thread's LOG_E and LOG_I (include/rtdbg.h) with colour on and DBG_TAG "RS485", as fm15l013.c's FM15_LOG */
#define RS485_LOG(header, ...)                                                                                         \
    do {                                                                                                               \
        rt_kprintf(header);                                                                                            \
        rt_kprintf(__VA_ARGS__);                                                                                       \
        rt_kprintf("\033[0m\n");                                                                                       \
    } while (0)
#define LOG_E(...) RS485_LOG("\033[31m[E/RS485] ", __VA_ARGS__)
#define LOG_I(...) RS485_LOG("\033[32m[I/RS485] ", __VA_ARGS__)

void rs485_open(void)
{
    g_rs485_device = rt_device_find(g_rs485_name);
    if (g_rs485_device == NULL) {
        LOG_E("find %s failed!\n", g_rs485_name);
        return;
    }
    LOG_I("find %s success!\n", g_rs485_name);
    if (rt_device_init(g_rs485_device) != 0)
        LOG_E("init %s failed!\n", g_rs485_name);
    LOG_I("init %s success!\n", g_rs485_name);
    if (rt_device_open(g_rs485_device, RS485_OPEN_FLAGS) != 0)
        LOG_E("open %s failed!\n", g_rs485_name);
}
