/* cfs0 app: the box state's clear before the motor module's next step, and the feeder's reverse detooth, which runs
 * the hub against its direction while the slot's output is applied and then turns it back. */
#include "app_l3up.h"

#define DETOOTH_REVERSE_SPEED 255
#define DETOOTH_REVERSE_MS 60
#define HUB_BC_UNSET 0xff

void box_state_clear(void)
{
    g_box.error = 0;
    g_box.state = 0;
    led_idle_show();
}

void detooth_reverse(uint8_t slot)
{
    rt_kprintf("\033[33m[W/system] ");
    rt_kprintf("feeder reverse detooth slot_id:%d", slot);
    rt_kprintf("\033[0m\n");
    uint8_t out = hub_dir();
    uint8_t speed = hub_speed();
    uint8_t seen = HUB_BC_UNSET;
    g_detooth.at_02 = 1;
    hub_stop();
    (out ? hub_forward : hub_reverse)(DETOOTH_REVERSE_SPEED);
    rt_thread_mdelay(DETOOTH_REVERSE_MS);
    uint32_t level = rt_hw_interrupt_disable();
    if (hub_speed_before() == seen) {
        out = hub_dir();
        speed = hub_speed();
        seen = speed;
        rt_kprintf("\033[33m[W/system] ");
        rt_kprintf("hub reverse update [dir:%s, speed:%d]", out ? "out" : "in", speed);
        rt_kprintf("\033[0m\n");
    }
    rt_hw_interrupt_enable(level);
    hub_stop();
    rt_kprintf("\033[33m[W/system] ");
    rt_kprintf("feeder reverse detooth force");
    rt_kprintf("\033[0m\n");
    slot_output_apply(slot, out != 0);
    level = rt_hw_interrupt_disable();
    if (hub_speed_before() != seen) {
        out = hub_dir();
        speed = hub_speed();
        rt_kprintf("\033[33m[W/system] ");
        rt_kprintf("detooth update [dir:%s, speed:%d]", out ? "out" : "in", speed);
        rt_kprintf("\033[0m\n");
    }
    rt_hw_interrupt_enable(level);
    (out ? hub_reverse : hub_forward)(speed);
    g_detooth.at_02 = 0;
}
