/* mot_023 0xa0ea, Store +0x113c: erases the header page with interrupts off. GPLv3. */
#include "ch32v30x.h"
#include "store.h"

void store_hdr_erase(Store *self)
{
    __disable_irq();
    self->mcu->flash_fast_unlock();
    store_erase_flag = 1;
    store_erase_addr = self->hdr;
    self->mcu->flash_page_erase(self->hdr, 0);
    self->mcu->delay_ms(self->mcu, 1000);
    self->mcu->flash_fast_lock();
    __enable_irq();
}
