/* mot_023 0x9770, Dq +0x48: the inverse Park transform by theta. GPLv3. */
#include "ctrl.h"
#include "fastmath.h"

void dq_ipark(float *alpha, float *beta, float d, float q, float theta)
{
    float s = sin_fast(theta);
    float c = cos_fast(theta);

    *alpha = d * c - q * s;
    *beta = d * s + q * c;
}
