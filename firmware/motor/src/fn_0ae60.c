/* mot_023 0xae60, Store +0x1130: copies the header page out. GPLv3. */
#include <string.h>
#include "store.h"

StoreHdr *store_hdr_read(Store *self, StoreHdr *dst)
{
    return memcpy(dst, (const void *)self->hdr, sizeof(StoreHdr));
}
