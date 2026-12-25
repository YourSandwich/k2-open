/* mot_023 0x9d3c, Store +0x10f8: loads every registered parameter from flash. GPLv3. */
#include "store.h"

uint8_t store_load_all(Store *self)
{
    uint16_t id;
    uint32_t off = 0;
    uint8_t r = 0;

    for (id = 0; id <= self->max_id; id++) {
        if (self->param[id].ptr) {
            r = self->param_io(self, self->param[id], off, STORE_LOAD, "");
            off += self->param[id].size;
        }
    }
    return r;
}
