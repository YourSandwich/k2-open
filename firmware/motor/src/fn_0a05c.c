/* mot_023 0xa05c, Store +0x1128: copies one parameter's variable by name into store_peek. GPLv3. */
#include "store.h"

uint8_t store_get_key(Store *self, const char *key)
{
    uint16_t id;
    uint32_t off = 0;

    if (self->find(self, key, &id, &off) == 1) {
        return self->param_io(self, self->param[id], off, STORE_GET, &store_peek);
    }
    return 0;
}
