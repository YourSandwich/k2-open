/* cfs0 app: a slot's material check against the four inputs, slot_state_request's lookup. */
#include "app_l3up.h"

uint8_t slot_empty_error(uint8_t slot)
{
    uint8_t present = 0;

    for (uint8_t i = 0; i < CFS_SLOTS; i++) {
        if (input_read(i) == 0)
            present |= 1u << i;
    }
    if (slot < CFS_SLOTS)
        return (present & (uint8_t)(1u << slot)) ? 0 : ERR_SLOT_OUT;
    return present ? 0 : ERR_ALL_OUT;
}
