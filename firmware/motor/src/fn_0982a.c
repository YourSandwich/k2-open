/* mot_023 0x982a, Leso +0x160: the observer gains from the three poles, (s + wp)(s + ws)(s + wd) = s^3 + beta1 s^2 +
 * beta2 s + beta3, then td's rescale. GPLv3. */
#include "ctrl.h"

void leso_rescale(Leso *self)
{
    self->beta1 = self->wp + self->ws + self->wd;
    self->beta2 = self->wp * (self->ws + self->wd) + self->ws * self->wd;
    self->beta3 = self->wp * self->ws * self->wd;
    self->td.rescale(&self->td);
}
