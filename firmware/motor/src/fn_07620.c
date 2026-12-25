/* mot_023 0x7620, Motor +0x3c (called by sys_construct): clears all but pole_pairs and the slots, installs itself and
 * motor_init, and sets the motor's defaults: 50 pole pairs, R 0.78 ohm, L 1.4 mH, Ke, 24 V; mot_022's own R, L, Ke and
 * two more under MOT_VARIANT 22. GPLv3. */
#include <stddef.h>
#include <string.h>
#include "ctrl.h"

void motor_construct(Motor *self)
{
    memset((uint8_t *)self + 2, 0, offsetof(Motor, construct) - 2);
    self->pole_pairs = 50;
#if MOT_VARIANT == 22
    self->R = 2.0f;
    self->L = 0.0012f;
    self->Ke = 0.0463f;
    self->f_10 = 0.088f;
#else
    self->R = 0.78f;
    self->L = 0.0014f;
    self->Ke = 0.098676056f;
    self->f_10 = 0.32f;
#endif
    self->f_14 = 0.06f;
    self->f_18 = 0.01f;
    self->f_1c = 0.01f;
    self->f_20 = 1.8f;
    self->f_24 = 2.0f;
    self->u_scale = 24.0f;
    self->f_2c = 2.5f;
#if MOT_VARIANT == 22
    self->f_30 = 1.0f;
#else
    self->f_30 = 1.5f;
#endif
    self->f_34 = 70.0f;
    self->construct = motor_construct;
    self->init = motor_init;
}
