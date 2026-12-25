/* cfs0 app: the hub inputs' scan for the first slot reading low. */
#include "app_l3up.h"

uint8_t hub_low_slot(void)
{
    for (uint8_t slot = 0; slot < CFS_SLOTS; slot++) {
        if (hub_input_read(slot) == 0)
            return slot;
    }
    return CFS_SLOTS;
}
