/* mot_023 0xf6f8, command 01 reboot: from a frame only when its first data byte is 0, from the text shell after a
 * line. GPLv3. */
#include "cmd.h"
#include "out.h"

void cmd_reboot(Sys *self, void *arg)
{
    if (self->comm.from_frame != 1) {
        out_puts("reboot\r\n");
        self->reboot(self);
        return;
    }
    if (self->comm.data[0] == 0) {
        self->reboot(self);
    }
}
