/* mot_023 0x9dc6, Store +0x10fc: prints one parameter by name. GPLv3. */
#include "store.h"

uint8_t store_print_key(Store *self, const char *key)
{
    uint16_t id;
    uint32_t off = 0;

    if (self->find(self, key, &id, &off) == 1) {
        return self->param_io(self, self->param[id], off, STORE_PRINT, "");
    }
    return 0;
}
