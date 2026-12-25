/* mot_023 0x9216 (installed by 0x6618): Fwc's init: installs fwc_step and takes the speed from the feed-forward
 * (spd_src 0) or the feedback (spd_src 1) source. GPLv3. */
#include "ctrl.h"

void fwc_init(Fwc *self)
{
    self->step = fwc_step;
    switch (self->spd_src) {
    case 0:
        self->spd_p = self->spd_ffd_src;
        break;
    case 1:
        self->spd_p = self->spd_fdb_src;
        break;
    }
}
