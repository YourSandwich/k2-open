/* The kernel's console device "jlinkRtt" on SEGGER RTT, input polled by the idle thread (0x08024cd8-0x08024d75). GPLv3. */
#include <rthw.h>
#include <rtthread.h>
#include <rtdevice.h>
#include "segger_rtt.h"

static struct rt_serial_device rtt_serial;

static rt_err_t rtt_configure(struct rt_serial_device *serial, struct serial_configure *cfg)
{
    return RT_EOK;
}

static rt_err_t rtt_control(struct rt_serial_device *serial, int cmd, void *arg)
{
    return RT_EOK;
}

static int rtt_putc(struct rt_serial_device *serial, char c)
{
    SEGGER_RTT_PutChar(0, c);
    return 0;
}

static int rtt_getc(struct rt_serial_device *serial)
{
    return SEGGER_RTT_GetKey();
}

static const struct rt_uart_ops rtt_ops = {rtt_configure, rtt_control, rtt_putc, rtt_getc, RT_NULL};

static void rtt_poll(void)
{
    while (SEGGER_RTT_HasKey() != 0)
        rt_hw_serial_isr(&rtt_serial, RT_SERIAL_EVENT_RX_IND);
}

int rtt_console_init(void)
{
    struct serial_configure config = RT_SERIAL_CONFIG_DEFAULT;

    SEGGER_RTT_Init();
    rt_thread_idle_sethook(rtt_poll);
    SEGGER_RTT_SetTerminal(0);
    SEGGER_RTT_ConfigUpBuffer(0, "RTTUP", RT_NULL, 0, 4);
    SEGGER_RTT_ConfigDownBuffer(0, "RTTDOWN", RT_NULL, 0, 0);
    rtt_serial.ops = &rtt_ops;
    rtt_serial.config = config;
    rt_hw_serial_register(&rtt_serial, "jlinkRtt", RT_DEVICE_FLAG_RDWR | RT_DEVICE_FLAG_INT_RX, RT_NULL);
    SEGGER_RTT_printf(0, "\r\n SEGGER_RTT ADDRESS:%p \r\n", &_SEGGER_RTT);
    return 0;
}
