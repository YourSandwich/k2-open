/* mot_023 0x10c04, command 16 spd_data: for a frame only, 0x0a and then the 10 speed trace entries byte by byte,
 * oldest first from trace_idx, sent as one reply. GPLv3. */
#include "cmd.h"

void cmd_spd_data(Sys *self, void *arg)
{
    if (self->comm.from_frame == 1) {
        self->comm.put(&self->comm, 0x0a);
        for (int i = 0; i < 10; i++) {
            const uint8_t *entry = (const uint8_t *)&self->trace_spd[(self->trace_idx + i) % 10];
            for (unsigned j = 0; j < sizeof(Trace); j++) {
                self->comm.put(&self->comm, entry[j]);
            }
        }
        self->reply_send(self);
    }
}
