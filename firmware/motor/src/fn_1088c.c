/* mot_023 0x1088c, command 12 dev_uuid: for a frame only; data[0] 2 sends the 8 id bytes; 1 with 8 more bytes that
 * differ from the store's record writes them there, saves the record and on success takes them as the id, then sends
 * the id; other values get no reply. GPLv3. */
#include <string.h>
#include "cmd.h"
#include "store.h"

void cmd_dev_uuid(Sys *self, void *arg)
{
    if (self->comm.from_frame == 1) {
        uint8_t *data = self->comm.data;
        if (data[0] == 1) {
            if (self->comm.data_len >= 8 && memcmp(self->store->hdr_ram.uuid, &data[1], 8) != 0) {
                memcpy(self->store->hdr_ram.uuid, &data[1], 8);
                if (self->store->hdr_write(self->store, &self->store->hdr_ram) == 0) {
                    memcpy(self->id_1e, self->store->hdr_ram.uuid, 8);
                }
            }
        } else if (data[0] != 2) {
            return;
        }
        for (int i = 0; i < 8; i++) {
            self->comm.put(&self->comm, self->id_1e[i]);
        }
        self->reply_send(self);
    }
}
