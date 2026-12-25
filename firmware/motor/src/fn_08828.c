/* mot_023 0x8828, Bytes +0x240: appends one byte; no bound check on len here, as stock. GPLv3. */
#include "bytes.h"

void bytes_put(Bytes *self, uint8_t c)
{
    self->buf[self->len] = c;
    self->len++;
}
