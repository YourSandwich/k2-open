/* mot_023 0xa27e, Store +0x110c: 1 with the parameter's id and flash offset when a registered name equals key, else
 * 0. GPLv3. */
#include <string.h>
#include "store.h"

uint8_t store_find(Store *self, const char *key, uint16_t *id, uint32_t *off)
{
    *off = 0;
    for (*id = 0; *id <= self->max_id; (*id)++) {
        if (self->param[*id].ptr) {
            if (strcmp(self->param[*id].name, key) == 0) {
                return 1;
            }
            *off += self->param[*id].size;
        }
    }
    return 0;
}
