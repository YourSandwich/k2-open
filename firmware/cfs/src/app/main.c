/* cfs0 app: start-up state main reads (cfs0_153.md section 4, the secure-chip branch at pool 0x08003454). */
#include "app.h"

uint8_t secure_chip_get(void)
{
    return g_secure_chip;
}
