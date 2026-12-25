/* cfs0 app: a slot's feeder speed, the slot passed on signed as stock's sxtb does, whether it stands, and all stopped. */
#include "app_l3up.h"

uint8_t feeder_speed_get(uint8_t slot)
{
    return feeder_speed((int8_t)slot);
}

uint8_t feeder_stopped(uint8_t slot)
{
    return feeder_speed_get(slot) == 0;
}

int feeders_stop_0(void)
{
    feeders_stop();
    return 0;
}
