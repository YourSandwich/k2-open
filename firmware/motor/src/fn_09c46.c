/* mot_023 0x9c46, Store +0x10d4: registers parameter id: its variable, size, type and names; counts it, adds its size
 * and raises max_id. GPLv3. */
#include "store.h"

void store_reg(Store *self, uint16_t id, uint8_t type, void *ptr, uint8_t size, const char *type_name,
               const char *name)
{
    Param *p = &self->param[id];

    p->ptr = ptr;
    p->type_name = type_name;
    p->name = name;
    p->size = size;
    p->type = type;
    self->count++;
    self->total += size;
    if (self->max_id < id) {
        self->max_id = id;
    }
}
