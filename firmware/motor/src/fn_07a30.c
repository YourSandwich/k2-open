/* mot_023 0x7a30: ADRC's fal(e, alpha, delta): e * delta^(alpha - 1) inside |e| <= delta, sign(e) * |e|^alpha
 * outside, in the sign-function form (half weights where e + delta or e - delta is exactly 0). GPLv3. */
#include <math.h>
#include "fastmath.h"

/* Stock tests x <= 0 first, so a NaN counts as positive. */
static int sign_of(float x)
{
    if (!(x <= 0)) {
        return 1;
    }
    return -(x < 0);
}

float fal(float e, float alpha, float delta)
{
    float lin = powf(delta, alpha - 1.0f) * (e * 0.5f);
    int sp = sign_of(e + delta);
    int sm = sign_of(e - delta);
    /* Stock's build folded the linear term to 0 where both signs are +1 only; elsewhere it multiplies. */
    float y = sp == 1 && sm == 1 ? 0.0f : (sp - sm) * lin;
    float t = powf(fabsf(e), alpha) * fabsf((sp + sm) * 0.5f);

    if (!(e <= 0)) {
        y += t;
    } else if (e < 0) {
        y -= t;
    }
    return y;
}
