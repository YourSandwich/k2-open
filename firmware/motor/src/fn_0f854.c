/* mot_023 0xf854, command 05 control: control off, on or toggled (frame 1/2/3, shell "en 0"/"en 1"/"toggle", no
 * reply; frame and shell keep separate toggle states), frame 4 replies the hold level, control and drive enable.
 * GPLv3. */
#include <string.h>
#include "cmd.h"
#include "ctrl.h"
#include "drv.h"

uint16_t control_toggle_frame;
uint16_t control_toggle_shell;

void cmd_control(Sys *self, void *arg)
{
    if (self->comm.from_frame == 1) {
        switch (self->comm.data[0]) {
        case 1:
            self->control_switch(self, 0);
            break;
        case 2:
            self->control_switch(self, 1);
            break;
        case 3:
            control_toggle_frame = !control_toggle_frame;
            if (control_toggle_frame) {
                self->control_switch(self, 1);
            } else {
                self->control_switch(self, 0);
            }
            break;
        case 4:
            self->comm.put(&self->comm, (uint8_t)self->pulse.hold);
            self->comm.put(&self->comm, (uint8_t)self->ctrl->enabled);
            self->comm.put(&self->comm, (uint8_t)self->drv->enabled);
            self->reply_send(self);
            break;
        }
        return;
    }
    char (*words)[50] = arg;
    if (strcmp(words[1], "en") == 0) {
        if (strcmp(words[2], "0") == 0) {
            self->control_switch(self, 0);
        } else if (strcmp(words[2], "1") == 0) {
            self->control_switch(self, 1);
        }
    } else if (strcmp(words[1], "toggle") == 0) {
        control_toggle_shell = !control_toggle_shell;
        if (control_toggle_shell) {
            self->control_switch(self, 1);
        } else {
            self->control_switch(self, 0);
        }
    }
}
