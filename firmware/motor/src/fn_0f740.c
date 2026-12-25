/* mot_023 0xf740, command 02 encoder_calibrate: clears +0x1d, then the encoder register check, (0, 2) for a frame
 * and (1, 1) from the text shell. GPLv3. */
#include "cmd.h"

void cmd_encoder_calibrate(Sys *self, void *arg)
{
    self->enc_reg_checked = 0;
    if (self->comm.from_frame == 1) {
        self->enc_reg_check(self, 0, 2);
    } else {
        self->enc_reg_check(self, 1, 1);
    }
}
