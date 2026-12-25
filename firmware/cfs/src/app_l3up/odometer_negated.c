/* cfs0 app: the filament a print took, in millimetres: the one wheel serves every slot, so the slot goes unread. */
#include "app_l3up.h"

float filament_mm(uint8_t slot)
{
    (void)slot;
    return -wheel_mm();
}
