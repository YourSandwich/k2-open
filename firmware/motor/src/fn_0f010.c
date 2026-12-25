/* mot_023 0xf010, sys+0xa28: while help_show_on, prints one command's help one piece per call: "[<name>]: ", its
 * text_8, then text_c in chunks of len / 30 bytes every fifth call, then a line end; past step 15 it ends. GPLv3. */
#include <string.h>
#include "out.h"
#include "sys.h"

/* Defined in this file as in stock: GCC then forms their addresses once, through section anchors, as stock does. */
int16_t help_show_step, help_show_len, help_show_pos, help_show_sub;
uint16_t help_show_chunk;

void sys_help_show(Sys *self)
{
    const char *tail;
    int16_t next;

    if (self->help_show_on == 0) {
        return;
    }
    /* The labels give stock's layout: put is its one out_puts for cases 12, 3 and 0, count its one step increment. */
    switch (help_show_step) {
    case 12:
        tail = "\r\n";
    put:
        out_puts(tail);
    count:
        /* Read as unsigned: stock's lhu. */
        next = *(uint16_t *)&help_show_step + 1;
        break;
    case 10:
        help_show_len = strlen(self->cmds[self->help_show_idx].text_c);
        help_show_pos = 0;
        help_show_sub = 0;
        help_show_chunk = help_show_len / 30;
        next = 11;
        break;
    case 3:
        out_puts(self->cmds[self->help_show_idx].text_8);
        tail = "\r\n";
        goto put;
    case 0:
        out_text[0] = '[';
        out_text[1] = 0;
        out_puts(out_text);
        out_puts(self->cmds[self->help_show_idx].name);
        tail = "]: ";
        goto put;
    case 11:
        if (help_show_pos >= help_show_len) {
            next = 12;
            break;
        }
        if (help_show_sub == 0) {
            out_write(self->cmds[self->help_show_idx].text_c + help_show_pos, help_show_chunk);
            help_show_pos += help_show_chunk;
        }
        help_show_sub = (help_show_sub + 1) % 5;
        next = help_show_step;
        break;
    case 1 ... 2:
    case 4 ... 9:
    case 13 ... 15:
        goto count;
    default:
        self->help_show_on = 0;
        self->help_show_idx = 0;
        next = 0;
        break;
    }
    help_show_step = next;
}
