/* mot_023 0x971c, Dq +0x44: the Park transform by theta. GPLv3. */
#include "ctrl.h"
#include "fastmath.h"

void dq_park(float *d, float *q, float a, float b, float theta)
{
    float s = sin_fast(theta);
    float c = cos_fast(theta);

    *d = a * c + b * s;
    *q = -a * s + b * c;
}
