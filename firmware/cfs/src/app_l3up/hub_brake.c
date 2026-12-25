/* cfs0 app: the hub's brake pin PE4 (cfs_feed.decode.md, "Hub BLDC") driven high, then whether the hub still turns
 * 300 ms later. */
#include "app_l3up.h"

#define HUB_BRAKE_PIN 68
#define HUB_BRAKE_SETTLE_MS 300

int hub_brake_test(void)
{
    rt_pin_write(HUB_BRAKE_PIN, 1);
    rt_thread_mdelay(HUB_BRAKE_SETTLE_MS);
    return hub_rps_abs() > 0;
}
