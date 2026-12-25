/* mot_023 0x9cae, Store +0x10f0: loads one parameter by name from flash. GPLv3. */
#include "store.h"

uint8_t store_load_key(Store *self, const char *key)
{
    uint16_t id;
    uint32_t off = 0;

    if (self->find(self, key, &id, &off) == 1) {
        return self->param_io(self, self->param[id], off, STORE_LOAD, "");
    }
    return 0;
}
