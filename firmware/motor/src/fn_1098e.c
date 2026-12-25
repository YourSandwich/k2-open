/* mot_023 0x1098e, command 0f version: for a frame, 12 bytes, each value high byte first: firmware, command system,
 * protection, flash parameters, logger; from the text shell without a second word, the sys task prints it. GPLv3. */
#include "cmd.h"
#include "logger.h"
#include "store.h"

void cmd_version(Sys *self, void *arg)
{
    if (self->comm.from_frame == 1) {
        self->comm.put(&self->comm, byte_at(&self->fw_version, 3));
        self->comm.put(&self->comm, byte_at(&self->fw_version, 2));
        self->comm.put(&self->comm, byte_at(&self->fw_version, 1));
        self->comm.put(&self->comm, byte_at(&self->fw_version, 0));
        self->comm.put(&self->comm, byte_at(&self->comm.version, 1));
        self->comm.put(&self->comm, byte_at(&self->comm.version, 0));
        self->comm.put(&self->comm, byte_at(&self->protect.version, 1));
        self->comm.put(&self->comm, byte_at(&self->protect.version, 0));
        self->comm.put(&self->comm, byte_at(&self->store->flash_param_version, 1));
        self->comm.put(&self->comm, byte_at(&self->store->flash_param_version, 0));
        self->comm.put(&self->comm, byte_at(&self->logger->version, 1));
        self->comm.put(&self->comm, byte_at(&self->logger->version, 0));
        self->reply_send(self);
    } else {
        const uint8_t (*words)[50] = arg;
        if (words[1][0] == 0) {
            self->version_req = 1;
        }
    }
}
