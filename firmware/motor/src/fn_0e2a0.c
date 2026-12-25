/* mot_023 0xe2a0, sys+0xa5c: when a frame came in, clears the flag and parses it, or answers more than one frame with
 * the help hint; returns whether there was one. GPLv3. */
#include <stdio.h>
#include "sys.h"

uint8_t sys_frame_poll(Sys *self)
{
    if (self->comm.rx_ok != 0) {
        self->comm.rx_ok = 0;
        if (self->comm.rx_frames > 1) {
            printf("Invalid datapack.\r\n");
            printf("Please enter 'help' to view the valid datapack type.\r\n");
        } else {
            self->parse_frame(self);
        }
        return 1;
    }
    return 0;
}
