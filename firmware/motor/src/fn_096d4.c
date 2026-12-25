/* mot_023 0x96d4, Dq +0x40: the inverse Clarke transform into three phase values. GPLv3. */
#include "ctrl.h"

void dq_iclarke(float *a, float *b, float *c, float alpha, float beta)
{
    *a = alpha;
    *b = -0.5f * alpha + 0.866025f * beta;
    *c = -0.5f * alpha - 0.866025f * beta;
}
