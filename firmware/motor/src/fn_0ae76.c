/* mot_023 0xae76, Store +0x1134: stamps src with the magic and its byte sum and programs it into the header page,
 * up to three times until it reads back equal; 0 on success. GPLv3. */
#include <stddef.h>
#include <string.h>
#include "ch32v30x.h"
#include "store.h"

uint8_t store_hdr_write(Store *self, StoreHdr *src)
{
    const uint8_t *p = (const uint8_t *)src;
    uint16_t sum = 0;
    uint16_t i;
    uint8_t tries = 3;

    src->magic = STORE_HDR_MAGIC;
    while (p != (const uint8_t *)src + offsetof(StoreHdr, sum)) {
        sum += *p++;
    }
    src->sum = sum;
    do {
        __disable_irq();
        self->mcu->flash_fast_unlock();
        self->mcu->flash_page_erase(self->hdr, 0);
        self->mcu->delay_ms(self->mcu, 1000);
        for (i = 0; i < sizeof(StoreHdr); i += 2) {
            self->mcu->flash_halfword_program(self->hdr, i, ((const uint16_t *)src)[i / 2]);
            self->mcu->delay_ms(self->mcu, 20);
        }
        self->mcu->flash_fast_lock();
        __enable_irq();
        if (memcmp((const void *)self->hdr, src, sizeof(StoreHdr)) == 0) {
            return 0;
        }
    } while (--tries);
    return 1;
}
