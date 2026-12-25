/* mot_023 0xfcc8 (with its tails 0xfffe and 0x101a0), command 07 flash_param: frame 1 defaults then reboot, 2 check,
 * 3 save all, 4 load all, 5 write one parameter, 6 read one; shell "reset", "check", "save all|<key>", "write <key>
 * <text>". Saves and writes run with the control off and turn it back on only without an alarm. GPLv3. */
#include "cmd_param.h"
#include "ctrl.h"

void cmd_flash_param(Sys *self, void *arg)
{
    uint16_t was_on;
    uint8_t r;

    if (self->comm.from_frame == 1) {
        switch (self->comm.data[0]) {
        case 1:
            self->use_default_param = 1;
            self->store->save_key(self->store, "use_default_param");
            self->rebuild(self);
            self->reboot(self);
            break;
        case 2:
            r = self->store->verify(self->store);
            if (r) {
                self->comm.put(&self->comm, 1);
            } else {
                self->comm.put(&self->comm, 0);
            }
            self->comm.put(&self->comm, (uint8_t)self->store->checksum);
            self->comm.put(&self->comm, self->store->checksum >> 8);
            self->comm.put(&self->comm, (uint8_t)self->store->flash_checksum);
            self->comm.put(&self->comm, self->store->flash_checksum >> 8);
            self->reply_send(self);
            break;
        case 3:
            was_on = self->ctrl->enabled;
            self->control_switch(self, 0);
            self->store->save_all(self->store);
            if (self->protect.alarm == 0) {
                self->control_switch(self, was_on);
            }
            self->comm.put(&self->comm, 1);
            self->reply_send(self);
            break;
        case 4:
            self->store->load_all(self->store);
            break;
        case 5: {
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
            self->reply_send(self);
            if (self->store->reboot_after_write == 1) {
                self->reboot(self);
            }
            break;
        }
        case 6:
            self->store->peek_key(self->store, self->store->param[self->comm.data[1]].name);
            param_put(self);
            self->reply_send(self);
            break;
        }
        return;
    }
    char (*words)[50] = arg;
    if (strcmp(words[1], "reset") == 0) {
        self->control_switch(self, 0);
        self->use_default_param = 1;
        self->store->save_key(self->store, "use_default_param");
        self->rebuild(self);
        printf("\r\nRebooting system...\r\n");
        self->reboot(self);
    } else if (strcmp(words[1], "check") == 0) {
        r = self->store->verify(self->store);
        if (r) {
            sprintf(out_text, "[%d | %d]: ", self->store->flash_checksum, self->store->checksum);
            out_puts(out_text);
            out_puts("flash check pass!\r\n");
        } else {
            sprintf(out_text, "[%d | %d]: ", self->store->flash_checksum, self->store->checksum);
            out_puts(out_text);
            out_puts("flash check failed!\r\n");
        }
    } else if (strcmp(words[1], "save") == 0) {
        was_on = self->ctrl->enabled;
        self->control_switch(self, 0);
        if (strcmp(words[2], "all") == 0) {
            r = self->store->save_all(self->store);
        } else {
            r = self->store->save_key(self->store, words[2]);
        }
        if (self->protect.alarm == 0) {
            self->control_switch(self, was_on);
        }
        if (r) {
            out_puts("save done.\r\n");
        } else {
            out_puts("save Fail.\r\n");
        }
    } else if (strcmp(words[1], "write") == 0) {
        uint16_t id;
        uint32_t off;
        was_on = self->ctrl->enabled;
        self->control_switch(self, 0);
        if (self->store->find(self->store, words[2], &id, &off) == 1) {
            self->store->set_text(self->store, id, words[3]);
        }
        self->rebuild(self);
        out_puts("write done.\r\n");
        if (self->protect.alarm == 0) {
            self->control_switch(self, was_on);
        }
        if (self->store->reboot_after_write == 1) {
            self->reboot(self);
        }
    }
}
