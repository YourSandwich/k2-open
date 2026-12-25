/* mot_023 0xf992, command 06 sys_param: frame 01 <id> <value> sets parameter id through its text form and replies
 * its value, 02 <id> reads one, 03 applies the parameters and replies 1; shell "read all", "read <key>", "write <key>
 * <text>". A write runs with the control off and turns it back on only without an alarm. GPLv3. */
#include "cmd_param.h"
#include "ctrl.h"

void cmd_sys_param(Sys *self, void *arg)
{
    uint16_t was_on;

    if (self->comm.from_frame == 1) {
        switch (self->comm.data[0]) {
        case 1: {
            char text[12];
            param_from_frame(self, text);
            was_on = self->ctrl->enabled;
            self->control_switch(self, 0);
            self->store->set_text(self->store, self->comm.data[1], text);
            self->rebuild(self);
            if (self->protect.alarm == 0) {
                self->control_switch(self, was_on);
            }
            param_put(self);
            break;
        }
        case 2:
            self->store->get_key(self->store, self->store->param[self->comm.data[1]].name);
            param_put(self);
            break;
        case 3:
            sys_params_apply(self);
            self->comm.put(&self->comm, 1);
            self->reply_send(self);
            return;
        default:
            return;
        }
        self->reply_send(self);
        return;
    }
    char (*words)[50] = arg;
    if (strcmp(words[1], "read") == 0) {
        if (strcmp(words[2], "all") == 0) {
            self->store->print_start(self->store);
        } else {
            self->store->print_key(self->store, words[2]);
        }
    } else if (strcmp(words[1], "write") == 0) {
        uint16_t id;
        uint32_t off;
        was_on = self->ctrl->enabled;
        self->control_switch(self, 0);
        id = 0;
        off = 0;
        if (self->store->find(self->store, words[2], &id, &off) == 1) {
            self->store->set_text(self->store, id, words[3]);
        }
        self->rebuild(self);
        out_puts("write done.\r\n");
        if (self->protect.alarm == 0) {
            self->control_switch(self, was_on);
        }
    }
}
