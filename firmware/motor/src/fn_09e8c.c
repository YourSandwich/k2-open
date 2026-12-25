/* mot_023 0x9e8c, Store +0x1118: erases the parameter area page by page (256 B) with interrupts off. GPLv3. */
#include "ch32v30x.h"
#include "store.h"

void store_erase_all(Store *self)
{
    uint16_t page;

    __disable_irq();
    self->mcu->flash_fast_unlock();
    for (page = 0; page < self->size >> 8; page++) {
        self->mcu->flash_page_erase(self->base, page);
    }
    self->mcu->flash_fast_lock();
    self->mcu->delay_ms(self->mcu, 1000);
    __enable_irq();
}
