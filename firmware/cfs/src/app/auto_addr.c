/* cfs0 app: the RS485 auto-addressing table, four 0x34-byte entries (beside the [D/RS485_AUTO_ADDR] strings). */
#include "app.h"

uint8_t auto_addr_has(uint32_t id)
{
    for (int i = 0; i < 4; i++)
        if (g_auto_addr[i].id == id)
            return 1;
    return 0;
}

uint8_t auto_addr_const_6(void)
{
    return 6;
}

int auto_addr_byte2_plus_3(const uint8_t *frame)
{
    return frame[2] + 3;
}

void device_uid_get(uint32_t *uid)
{
    if (uid) {
        uid[0] = DEVICE_UID[0];
        uid[1] = DEVICE_UID[1];
        uid[2] = DEVICE_UID[2];
    }
}
