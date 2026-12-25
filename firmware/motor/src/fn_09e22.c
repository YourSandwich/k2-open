/* mot_023 0x9e22, Store +0x1104: reads one parameter's flash value by name into store_peek. GPLv3. */
#include "store.h"

uint8_t store_peek_key(Store *self, const char *key)
{
    uint16_t id;
    uint32_t off = 0;

    if (self->find(self, key, &id, &off) == 1) {
        return self->param_io(self, self->param[id], off, STORE_PEEK, &store_peek);
    }
    return 0;
}
