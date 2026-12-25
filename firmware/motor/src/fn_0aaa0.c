/* mot_023 0xaaa0 (with 0xaaaa, its middle): sets parameter id's variable from text by its type. GPLv3. */
#include <stdlib.h>
#include <string.h>
#include "store.h"

void store_set_text(Store *self, uint8_t id, const char *text)
{
    Param *p = &self->param[id];

    if (!p->ptr) {
        return;
    }
    if (strcmp("uint16_t", p->type_name) == 0 || strcmp("int16_t", p->type_name) == 0) {
        *(uint16_t *)p->ptr = atoi(text);
    } else if (strcmp("uint32_t", p->type_name) == 0) {
        *(uint32_t *)p->ptr = atol(text);
    } else if (strcmp("int32_t", p->type_name) == 0) {
        *(int32_t *)p->ptr = atol(text);
    } else if (strcmp("float", p->type_name) == 0) {
        *(float *)p->ptr = atof(text);
    }
}
