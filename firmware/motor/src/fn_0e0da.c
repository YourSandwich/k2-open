/* mot_023 0xe0da, sys+0xa3c: zazen (rest) detection: a change of the pulse input restarts the count and restores the
 * gains; zazen_trigger_count calls without one apply the zazen gains. GPLv3. */
#include "sys.h"

void sys_zazen_poll(Sys *self)
{
    if (self->zazen_en != 0) {
        if (self->pulse.raw != self->pulse.raw_last) {
            self->zazen_count = 0;
            self->zazen_apply(self, 0);
        } else if (self->zazen_count != self->zazen_trigger_count) {
            self->zazen_count++;
        } else {
            self->zazen_apply(self, 1);
        }
    }
}
