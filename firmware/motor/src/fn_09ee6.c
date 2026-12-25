/* mot_023 0x9ee6, Store +0x1120: erases the one or two pages a parameter's flash value spans. GPLv3. */
#include "ch32v30x.h"
#include "store.h"

uint8_t store_erase_key(Store *self, const char *key)
{
    uint16_t id;
    uint32_t off = 0;
    uint16_t first, last;

    if (self->find(self, key, &id, &off) != 1) {
        return 1;
    }
    first = off >> 8;
    last = (self->param[id].size + off) >> 8;
    __disable_irq();
    self->mcu->flash_fast_unlock();
    self->mcu->flash_page_erase(self->base, first);
    if (first != last) {
        self->mcu->flash_page_erase(self->base, last);
    }
    self->mcu->flash_fast_lock();
    self->mcu->delay_ms(self->mcu, 1000);
    __enable_irq();
    return 1;
}
