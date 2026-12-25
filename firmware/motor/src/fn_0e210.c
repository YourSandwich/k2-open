/* mot_023 0xe210, sys+0xa4c, the EXTI8 body: samples the DIR pin on its edge. GPLv3. */
#include "sys.h"

void sys_exti_step(Sys *self)
{
    if (self->mcu->exti8_pending()) {
        self->dir_sample(self);
        self->mcu->exti8_clear();
    }
}
