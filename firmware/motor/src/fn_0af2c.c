/* mot_023 0xaf2c, Store +0x10e4: one step of the listing store_print_start begins: the count first, then one
 * registered parameter whenever store_tick (counting modulo 50) is 0; at the end printing stops and the tick is 2.
 * GPLv3. */
#include <stdio.h>
#include "out.h"
#include "store.h"

uint16_t store_tick;

void store_print_step(Store *self)
{
    if (self->printing != 1) {
        return;
    }
    if (self->print_id == 0 && store_tick == 0) {
        sprintf(out_text, "[Total_nums]: %d\r\n", self->count);
        out_puts(out_text);
    }
    while (!self->param[self->print_id].ptr && self->print_id <= self->max_id) {
        self->print_id++;
    }
    if (store_tick != 0) {
        store_tick = (store_tick + 1) % 50;
        return;
    }
    if (self->print_id <= self->max_id) {
        self->param_io(self, self->param[self->print_id], self->print_off, STORE_PRINT, "");
        self->print_off += self->param[self->print_id].size;
        if (self->print_id < self->max_id) {
            self->print_id++;
            store_tick = (store_tick + 1) % 50;
            return;
        }
    }
    self->printing = 0;
    store_tick = 2;
}
