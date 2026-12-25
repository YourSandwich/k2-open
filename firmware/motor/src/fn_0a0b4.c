/* mot_023 0xa0b4, Store +0x1134: 0 when the header page holds the magic and its byte sum, 1 without the magic, 2 on a
 * wrong sum. GPLv3. */
#include <stddef.h>
#include "store.h"

uint8_t store_hdr_check(Store *self)
{
    const StoreHdr *h = (const StoreHdr *)self->hdr;
    const uint8_t *p = (const uint8_t *)h;
    uint16_t sum = 0;

    if (h->magic != STORE_HDR_MAGIC) {
        return 1;
    }
    while (p != (const uint8_t *)h + offsetof(StoreHdr, sum)) {
        sum += *p++;
    }
    return h->sum != sum ? 2 : 0;
}
