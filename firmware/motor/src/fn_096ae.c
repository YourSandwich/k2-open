/* mot_023 0x96ae, Dq +0x3c: the Clarke transform of three phase values, without the scale. GPLv3. */
#include "ctrl.h"

void dq_clarke(float *alpha, float *beta, float a, float b, float c)
{
    *alpha = a - 0.5f * c - 0.5f * b;
    *beta = (b - c) * 0.866025f;
}
