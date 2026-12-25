/* mot_023 0x8860 (installed by 0x8dba): space-vector PWM for four legs. The signs of a, b, a-b and a+b give the
 * sector; eight sectors set t1 and t2 (any other keeps the old ones), scaled down when their sum passes 1; the legs
 * take ta, tb, tc in the sector's order and each duty is 1 minus its leg. GPLv3. */
#include "svpwm.h"

void svpwm_update(Svpwm *self)
{
    float a = self->in_a;
    float b = self->in_b;
    float sum;

    self->a = a;
    self->x = a - b;
    self->y = a + b;
    self->b = b;
    self->sa = a <= 0.0f;
    self->sb = b <= 0.0f;
    self->sx = self->x <= 0.0f;
    self->sy = self->y <= 0.0f;
    self->sector = self->sa * 8 + self->sb * 4 + self->sx * 2 + self->sy;
    switch (self->sector) {
    case 0:
        self->t1 = self->x;
        self->t2 = b;
        break;
    case 2:
        self->t1 = b - a;
        self->t2 = a;
        break;
    case 4:
        self->t1 = self->y;
        self->t2 = -b;
        break;
    case 5:
        self->t1 = -self->y;
        self->t2 = a;
        break;
    case 10:
        self->t1 = self->y;
        self->t2 = -a;
        break;
    case 11:
        self->t1 = -self->y;
        self->t2 = b;
        break;
    case 13:
        self->t1 = self->x;
        self->t2 = -a;
        break;
    case 15:
        self->t1 = b - a;
        self->t2 = -b;
        break;
    }
    sum = self->t1 + self->t2;
    self->t0 = (1.0f - sum) * 0.5f;
    if (sum > 1.0f) {
        self->t1 = self->t1 / sum;
        self->t2 = self->t2 / sum;
    }
    self->ta = self->t0;
    self->tb = self->ta + self->t1;
    self->tc = self->tb + self->t2;
    switch (self->sector) {
    case 0:
        self->leg[0] = self->ta;
        self->leg[1] = self->tb;
        self->leg[2] = self->tc;
        self->leg[3] = self->tc;
        break;
    case 2:
        self->leg[0] = self->tb;
        self->leg[1] = self->ta;
        self->leg[2] = self->tc;
        self->leg[3] = self->tc;
        break;
    case 4:
        self->leg[0] = self->ta;
        self->leg[1] = self->tc;
        self->leg[2] = self->tc;
        self->leg[3] = self->tb;
        break;
    case 5:
        self->leg[0] = self->tb;
        self->leg[1] = self->tc;
        self->leg[2] = self->tc;
        self->leg[3] = self->ta;
        break;
    case 10:
        self->leg[0] = self->tc;
        self->leg[1] = self->ta;
        self->leg[2] = self->tb;
        self->leg[3] = self->tc;
        break;
    case 11:
        self->leg[0] = self->tc;
        self->leg[1] = self->tb;
        self->leg[2] = self->ta;
        self->leg[3] = self->tc;
        break;
    case 13:
        self->leg[0] = self->tc;
        self->leg[1] = self->tc;
        self->leg[2] = self->tb;
        self->leg[3] = self->ta;
        break;
    case 15:
        self->leg[0] = self->tc;
        self->leg[1] = self->tc;
        self->leg[2] = self->ta;
        self->leg[3] = self->tb;
        break;
    }
    self->duty[0] = 1.0f - self->leg[0];
    self->duty[1] = 1.0f - self->leg[2];
    self->duty[2] = 1.0f - self->leg[1];
    self->duty[3] = 1.0f - self->leg[3];
}
