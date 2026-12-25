/* mot_023 0xa13a, Store +0x1100: prints every registered parameter after a line break. GPLv3. */
#include "out.h"
#include "store.h"

uint8_t store_print_all(Store *self)
{
    uint16_t id;
    uint32_t off = 0;
    uint8_t r = 0;

    out_puts("\r\n");
    for (id = 0; id <= self->max_id; id++) {
        if (self->param[id].ptr) {
            r = self->param_io(self, self->param[id], off, STORE_PRINT, "");
            off += self->param[id].size;
        }
    }
    return r;
}
