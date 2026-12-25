/* cfs0 app: the aging tests' place at its start, their error number and two limits; stock compares a float's bits as a
 * signed integer. */
#include "app.h"

void aging_init(void)
{
    g_aging.failed_step = 0;
    g_aging.step = 0;
    g_aging.error = 0;
    g_aging.slot = 0;
    g_aging.round = 1;
    g_aging.hundreds = 0;
}

uint8_t bit_pair(uint32_t n, uint32_t bits)
{
    uint32_t high = bits >> 4 & 1;

    if (bits >> n & 1)
        return high ? 3 : 1;
    return high ? 2 : 0;
}

static uint8_t over(uint8_t mode, float value, int32_t limit03, int32_t limit12, uint8_t error)
{
    union {
        float f;
        int32_t i;
    } v = {value};
    int32_t limit;

    if (mode == 0 || mode == 3)
        limit = limit03;
    else if (mode == 1 || mode == 2)
        limit = limit12;
    else
        return 0;
    if (v.i > limit) {
        g_aging.error = error;
        return 1;
    }
    return 0;
}

uint8_t aging_over_4(uint8_t mode, float value)
{
    return over(mode, value, 0x3f800000, 0x3f733333, 4);
}

uint8_t aging_over_5(uint8_t mode, float value)
{
    return over(mode, value, 0x3f933333, 0x3f8ccccd, 5);
}
