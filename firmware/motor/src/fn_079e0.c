/* mot_023 0x79e0: sqrt(x) as x / sqrt(x) from the 0x5f3759df estimate of 1/sqrt(x) and two Newton steps. GPLv3. */
#include <stdint.h>
#include "fastmath.h"

float sqrt_fast(float x)
{
    int32_t i = *(int32_t *)&x;
    float xhalf, y;

    i = 0x5f3759df - (i >> 1);
    y = *(float *)&i;
    xhalf = x * 0.5f;
    y = y * (1.5f - xhalf * (y * y));
    return x * y * (1.5f - xhalf * (y * y));
}
