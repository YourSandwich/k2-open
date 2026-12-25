/* mot_023 0xf690, command 00 help: asks the sys task for the help list of every command or for one command's text,
 * chosen by the frame's function code or by the name in the text shell's second word. GPLv3. */
#include <string.h>
#include "cmd.h"

void cmd_help(Sys *self, void *arg)
{
    if (self->comm.from_frame == 1) {
        if (self->comm.func == 0) {
            self->help_list_on = 1;
        } else {
            uint16_t idx = self->comm.func;
            if (idx < self->cmd_count) {
                self->help_show_on = 1;
                self->help_show_idx = idx;
            }
        }
        return;
    }
    char (*words)[50] = arg;
    int i;
    for (i = 0; i < self->cmd_count; i++) {
        if (strcmp(words[1], self->cmds[i].name) == 0) {
            self->help_show_on = 1;
            self->help_show_idx = i;
            break;
        }
    }
    if (i == self->cmd_count) {
        self->help_list_on = 1;
    }
}
