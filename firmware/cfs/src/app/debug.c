/* cfs0 app: the debug record at 0x20003778 (cfs_feed.decode.md: the one 0x08003726 prints, the motor-block latch saves). */
#include "app.h"

float feeder_voltage_now(void)
{
    return g_motor_info.feeder_voltage;
}

float feeder_voltage_max(void)
{
    return g_motor_info.feeder_voltage_max;
}

void feeder_voltages_clear(void)
{
    g_motor_info.feeder_voltage = 0.0f;
    g_motor_info.feeder_voltage_max = 0.0f;
}
