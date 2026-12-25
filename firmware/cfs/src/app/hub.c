/* cfs0 app: the hub BLDC's state at 0x20004960 (cfs_feed.decode.md, hub BLDC): rps +0x2c, FG count +0x30, stall +0x3c. */
#include "app.h"

void hub_fg_isr(void *args)
{
    (void)args;
    g_hub.fg_count++;
}

uint8_t hub_stalled(void)
{
    return g_hub.stall_count == 0;
}

void hub_load_watch(uint8_t value)
{
    g_hub.load_watch = value;
}

uint8_t hub_overloaded(void)
{
    return g_hub.overloaded;
}

uint8_t hub_dir(void)
{
    return g_hub.dir;
}

uint8_t hub_speed(void)
{
    return (uint8_t)g_hub.speed;
}

uint8_t hub_speed_before(void)
{
    return (uint8_t)g_hub.speed_before;
}

int32_t hub_rps_abs(void)
{
    return (int32_t)__builtin_fabsf(g_hub.rps);
}
