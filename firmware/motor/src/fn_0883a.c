/* mot_023 0x883a (stored at sys+0x6e0 by 0xb574): installs the two methods and copies rx_buf to rx. Returns 1.
 * GPLv3. */
#include "bytes.h"

uint8_t bytes_init(Bytes *self)
{
    self->report = bytes_report;
    self->put = bytes_put;
    self->rx = self->rx_buf;
    return 1;
}
