/* mot_023 0x9e7a, Store +0x10e8: one print_step through its slot. GPLv3. */
#include "store.h"

void store_print_poll(Store *self)
{
    self->print_step(self);
}
