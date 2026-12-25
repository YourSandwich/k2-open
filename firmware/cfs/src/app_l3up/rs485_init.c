/* cfs0 app: the rs485 start RT-Thread's init table runs (rs485_open, then the address set to 0xfe, unassigned,
 * and printed), and the FinSH command "reset". */
#include "app_l3up.h"

#define RS485_ADDR_UNSET 0xfe

int rs485_init(void)
{
    rs485_open();
    *g_rs485_addr = RS485_ADDR_UNSET;
    rt_kprintf("uid = %d\n", RS485_ADDR_UNSET);
    return 0;
}

int reset_command(void)
{
    rt_hw_cpu_reset();
    return 0;
}
