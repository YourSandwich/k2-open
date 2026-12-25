/* mot_023 0x78e8: sin(x) from the quarter-wave table (1303.79724 = 8192 steps / 2 pi, 1/32767 the scale). GPLv3. */
#include "fastmath.h"

float sin_fast(float x)
{
    return sin_steps(x);
}
