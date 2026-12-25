/* mot_023 0x104ba, command 0b boot: boot_key = 0x8567 for the bootloader, then the reboot method; from a frame only
 * when its first data byte is 0, from the text shell after an ok line. GPLv3. */
#include "cmd.h"
#include "out.h"

void cmd_boot(Sys *self, void *arg)
{
    if (self->comm.from_frame == 1) {
        if (self->comm.data[0] == 0) {
            self->boot_key = 0x8567;
            self->reboot(self);
        }
    } else {
        self->boot_key = 0x8567;
        out_puts("\r\nok\r\n");
        self->reboot(self);
    }
}
