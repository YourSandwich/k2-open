/* mot_023 0xef14, sys+0xa24: while help_list_on, prints the command table one piece per call: a header, then per
 * command "    <i>.[<name>]: " at step 0 and its text_8 at step 3, of 50 steps per command. GPLv3. */
#include <stdio.h>
#include "out.h"
#include "sys.h"

/* Defined in this file as in stock (start value -1): GCC then forms its address once, through a section anchor. */
int16_t help_list_step = -1;

void sys_help_list(Sys *self)
{
    if (self->help_list_on == 0) {
        return;
    }
    if (self->help_list_idx >= self->cmd_count) {
        self->help_list_on = 0;
        self->help_list_idx = 0;
        help_list_step = -1;
        return;
    }
    switch (help_list_step) {
    case -1:
        out_puts("All supported command:\r\n");
        help_list_step = 0;
        return;
    case 0:
        out_puts("    ");
        sprintf(out_text, "%d.[", self->help_list_idx);
        out_puts(out_text);
        out_puts(self->cmds[self->help_list_idx].name);
        out_puts("]: ");
        break;
    case 3:
        out_puts(self->cmds[self->help_list_idx].text_8);
        out_puts("\r\n");
        self->help_list_idx++;
        break;
    case 1 ... 2:
    case 4 ... 49:
        break;
    default:
        return;
    }
    help_list_step = (help_list_step + 1) % 50;
}
