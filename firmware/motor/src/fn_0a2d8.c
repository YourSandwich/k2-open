/* mot_023 0xa2d8, Store +0x1114: sums the flash halfwords of every parameter but STORE_SUM_ID, takes that one's flash
 * value as the stored sum (into sum_stored at the last id) and returns 1 when both agree. GPLv3. */
#include <string.h>
#include "store.h"

uint8_t store_verify(Store *self)
{
    uint16_t id;
    uint32_t off = 0;
    uint16_t stored = 0;
    uint8_t ok = 0;
    const char *t;

    self->checksum = 0;
    for (id = 0; id <= self->max_id; id++) {
        if (!self->param[id].ptr) {
            continue;
        }
        self->param_io(self, self->param[id], off, STORE_PEEK, &store_peek);
        if (id == STORE_SUM_ID) {
            stored = store_peek.h[0];
        } else {
            t = self->param[id].type_name;
            if (strcmp(t, "uint16_t") == 0 || strcmp(t, "int16_t") == 0) {
                self->checksum += store_peek.h[0];
            } else if (strcmp(t, "uint32_t") == 0 || strcmp(t, "int32_t") == 0 || strcmp(t, "float") == 0) {
                self->checksum += store_peek.h[0] + store_peek.h[1];
            }
        }
        if (id == self->max_id) {
            self->flash_checksum = stored;
            if (self->checksum == stored) {
                ok = 1;
            }
        }
        off += self->param[id].size;
    }
    return ok;
}
