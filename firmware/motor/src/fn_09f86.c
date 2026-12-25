/* mot_023 0x9f86, Store +0x1124: after store_erase_key, rewrites every parameter whose flash value starts in the
 * named parameter's first page or ends in its last page. find's id and off are reused as the loop's. GPLv3. */
#include "store.h"

uint8_t store_write_key(Store *self, const char *key)
{
    uint16_t id;
    uint32_t off = 0;
    uint16_t first, last;
    uint8_t ok = 0;

    if (self->find(self, key, &id, &off) == 1) {
        first = off >> 8;
        last = (self->param[id].size + off) >> 8;
        ok = 1;
        off = 0;
        for (id = 0; id <= self->max_id; id++) {
            if (self->param[id].ptr) {
                if (off >> 8 == first || (self->param[id].size + off) >> 8 == last) {
                    self->param_io(self, self->param[id], off, STORE_SAVE, "");
                }
                off += self->param[id].size;
            }
        }
    }
    return ok;
}
