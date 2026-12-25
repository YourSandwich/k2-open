/* cfs0 app: the feeder drivers' fields, 4 x 0xac at 0x20000270 (cfs_feed.decode.md, feeders YA..YD). */
#include "app.h"

void feeder_trim_cb_set(uint8_t i, void (*trim)(int32_t))
{
    g_feeder[i].trim = trim;
}

uint8_t feeder_steady(uint8_t i)
{
    return g_feeder[i].steady;
}

uint8_t feeder_dir(int8_t i)
{
    return (uint8_t)g_feeder[i].dir;
}

uint8_t feeder_speed(int8_t i)
{
    return (uint8_t)g_feeder[i].speed;
}
