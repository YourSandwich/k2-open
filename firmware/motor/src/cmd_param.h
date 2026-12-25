/* What commands 06 sys_param and 07 flash_param share; stock repeats this code in both. GPLv3. */
#ifndef CMD_PARAM_H
#define CMD_PARAM_H

#include <stdio.h>
#include <string.h>
#include "cmd.h"
#include "out.h"
#include "store.h"

/* Parameter data[1]'s value from data[2..] into store_peek and its text into text. As in stock, an unknown type
 * leaves text unset and a float text over 11 characters runs past it (notes/issues/motor_control_wrapper.md). */
static inline void param_from_frame(Sys *self, char text[12])
{
    const char *type = self->store->param[self->comm.data[1]].type_name;

    if (strcmp("uint16_t", type) == 0) {
        store_peek.h[0] = self->comm.data[2] | self->comm.data[3] << 8;
        sprintf(text, "%d", store_peek.h[0]);
    } else if (strcmp("int16_t", type) == 0) {
        store_peek.h[0] = self->comm.data[2] | self->comm.data[3] << 8;
        sprintf(text, "%d", (int16_t)store_peek.h[0]);
    } else if (strcmp("uint32_t", type) == 0 || strcmp("int32_t", type) == 0) {
        store_peek.h[0] = self->comm.data[2] | self->comm.data[3] << 8;
        store_peek.h[1] = self->comm.data[4] | self->comm.data[5] << 8;
        sprintf(text, "%d", (int)store_peek.u);
    } else if (strcmp("float", type) == 0) {
        store_peek.h[0] = self->comm.data[2] | self->comm.data[3] << 8;
        store_peek.h[1] = self->comm.data[4] | self->comm.data[5] << 8;
        strcpy(text, ftoa(store_peek.f, 6));
    }
}

/* Parameter data[1]'s value in store_peek, 2 or 4 bytes by its type, low byte first; none for an unknown type. */
static inline void param_put(Sys *self)
{
    const char *type = self->store->param[self->comm.data[1]].type_name;

    if (strcmp("uint16_t", type) == 0 || strcmp("int16_t", type) == 0) {
        self->comm.put(&self->comm, (uint8_t)store_peek.h[0]);
        self->comm.put(&self->comm, store_peek.h[0] >> 8);
    } else if (strcmp("uint32_t", type) == 0 || strcmp("int32_t", type) == 0 || strcmp("float", type) == 0) {
        self->comm.put(&self->comm, (uint8_t)store_peek.h[0]);
        self->comm.put(&self->comm, store_peek.h[0] >> 8);
        self->comm.put(&self->comm, (uint8_t)store_peek.h[1]);
        self->comm.put(&self->comm, store_peek.h[1] >> 8);
    }
}

#endif
