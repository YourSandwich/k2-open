/* mot_023 0xab4a, Store +0x111c: programs every parameter and reads each back, summing the halfwords; the parameter
 * STORE_SUM_ID is programmed last with that sum. A mismatch prints the parameter and its two values and returns 0;
 * a mismatch past STORE_SUM_ID still programs the sum and returns its check (notes/issues/motor_control_wrapper.md). GPLv3. */
#include <stdio.h>
#include <string.h>
#include "store.h"

uint8_t store_write_all(Store *self)
{
    uint16_t id;
    uint16_t bad;
    uint32_t off = 0;
    uint32_t sum_off = 0;
    uint32_t deferred = 0;
    uint8_t wrote = 0;
    const char *t;
    Param *p;

    self->checksum = 0;
    for (id = 0; id <= self->max_id; id++) {
        p = &self->param[id];
        if (!p->ptr) {
            continue;
        }
        if (id == STORE_SUM_ID) {
            deferred = 1;
            sum_off = off;
        } else {
            self->param_io(self, *p, off, STORE_SAVE, "");
            t = p->type_name;
            if (strcmp(t, "uint16_t") == 0 || strcmp(t, "int16_t") == 0) {
                self->param_io(self, *p, off, STORE_PEEK, &store_peek);
                if (store_peek.h[0] != *(uint16_t *)p->ptr) {
                    goto mismatch;
                }
                self->checksum += store_peek.h[0];
            } else if (strcmp(t, "uint32_t") == 0 || strcmp(t, "int32_t") == 0 || strcmp(t, "float") == 0) {
                self->param_io(self, *p, off, STORE_PEEK, &store_peek);
                if (store_peek.h[0] != ((uint16_t *)p->ptr)[0] || store_peek.h[1] != ((uint16_t *)p->ptr)[1]) {
                    goto mismatch;
                }
                self->checksum += store_peek.h[0] + store_peek.h[1];
            }
        }
        off += p->size;
        wrote = 1;
    }
    if (!deferred) {
        if (wrote) {
            return 1;
        }
        bad = id;
        goto fail;
    }
write_sum:
    self->flash_checksum = self->checksum;
    p = &self->param[STORE_SUM_ID];
    self->param_io(self, *p, sum_off, STORE_SAVE, "");
    t = p->type_name;
    if (strcmp(t, "uint16_t") == 0 || strcmp(t, "int16_t") == 0) {
        self->param_io(self, *p, sum_off, STORE_PEEK, &store_peek);
        if (store_peek.h[0] == *(uint16_t *)p->ptr) {
            return 1;
        }
    } else if (strcmp(t, "uint32_t") == 0 || strcmp(t, "int32_t") == 0 || strcmp(t, "float") == 0) {
        self->param_io(self, *p, sum_off, STORE_PEEK, &store_peek);
        if (store_peek.h[0] == ((uint16_t *)p->ptr)[0] && store_peek.h[1] == ((uint16_t *)p->ptr)[1]) {
            return 1;
        }
    } else {
        return 1;
    }
    bad = STORE_SUM_ID;
    goto fail;
mismatch:
    if (deferred) {
        goto write_sum;
    }
    bad = id;
fail:
    printf("suc: %d\r\n", 0);
    printf("Err data: [%d]: %s | %s\r\n", bad, self->param[bad].name, self->param[bad].type_name);
    printf("sys value: %d, %d\r\n", ((uint16_t *)self->param[bad].ptr)[0], ((uint16_t *)self->param[bad].ptr)[1]);
    printf("flash value: %d, %d\r\n", store_peek.h[0], store_peek.h[1]);
    return 0;
}
