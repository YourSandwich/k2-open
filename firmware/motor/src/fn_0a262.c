/* mot_023 0xa262, Store +0x10e0: starts the paced listing that store_print_step runs. GPLv3. */
#include "out.h"
#include "store.h"

void store_print_start(Store *self)
{
    self->printing = 1;
    self->print_id = 0;
    self->print_off = 0;
    out_puts("\r\n");
}
