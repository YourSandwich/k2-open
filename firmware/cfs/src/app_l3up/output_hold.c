/* cfs0 app: slot 0's output set on or off and held there for good, and every slot's output stopped and restored. */
#include "app_l3up.h"

#define SLOT_OUTPUT_SAVE 0xff

void slot0_output_on_hold(void)
{
    slot_output_set(0, 1, SLOT_OUTPUT_SAVE);
    for (;;) {
    }
}

void slot0_output_off_hold(void)
{
    slot_output_set(0, 0, SLOT_OUTPUT_SAVE);
    for (;;) {
    }
}

int feeders_stop(void)
{
    for (uint8_t slot = 0; slot < CFS_SLOTS; slot++)
        slot_output_restore(slot);
    return 0;
}
