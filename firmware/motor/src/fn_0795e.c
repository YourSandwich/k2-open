/* mot_023 0x795e: cos(x) as sin(pi/2 - x) from the quarter-wave table. GPLv3. */
#include "fastmath.h"

float cos_fast(float x)
{
    return sin_steps(1.57079637f - x);
}
