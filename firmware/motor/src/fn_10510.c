/* mot_023 0x10510, command 0c protection: frame 1-4 switch protection reporting or its mode and save the key, 5 clears
 * the alarm and error words, 6-11 reply with the error, alarm and warning words (after the alarm or error word the
 * stall pin goes low in emergency pin mode 2); shell "en 0"/"en 1". GPLv3. */
#include <string.h>
#include "cmd.h"
#include "drv.h"
#include "store.h"

/* Stock puts each word byte by byte, low byte first. */
static inline void put_word(Sys *self, const uint32_t *w)
{
    self->comm.put(&self->comm, byte_at(w, 0));
    self->comm.put(&self->comm, byte_at(w, 1));
    self->comm.put(&self->comm, byte_at(w, 2));
    self->comm.put(&self->comm, byte_at(w, 3));
}

void cmd_protection(Sys *self, void *arg)
{
    if (self->comm.from_frame == 1) {
        switch (self->comm.data[0]) {
        case 1:
            self->protect.report_en = 0;
            self->store->save_key(self->store, "protect_en");
            break;
        case 2:
            self->protect.report_en = 1;
            self->store->save_key(self->store, "protect_en");
            break;
        case 3:
            self->protect.report_mode = 0;
            self->store->save_key(self->store, "protect_report");
            break;
        case 4:
            self->protect.report_mode = 1;
            self->store->save_key(self->store, "protect_report");
            break;
        case 5:
            self->protect.alarm_raw = 0;
            self->protect.alarm_prev = 0;
            self->protect.alarm = 0;
            self->protect.err_raw = 0;
            self->protect.err_prev = 0;
            self->protect.err = 0;
            break;
        case 6:
            put_word(self, &self->protect.err_code_backup);
            self->reply_send(self);
            break;
        case 7:
            put_word(self, &self->protect.alarm);
            self->reply_send(self);
            if (self->emergency_pin_mode == 2) {
                self->mcu->pin_low(self->drv->io[DRV_IO_STALL].num);
            }
            break;
        case 8:
            put_word(self, &self->protect.warning_code_backup);
            self->reply_send(self);
            break;
        case 9:
            put_word(self, &self->protect.err);
            self->reply_send(self);
            if (self->emergency_pin_mode == 2) {
                self->mcu->pin_low(self->drv->io[DRV_IO_STALL].num);
            }
            break;
        case 10:
            put_word(self, &self->protect.err_code_backup);
            put_word(self, &self->protect.warning_code_backup);
            self->reply_send(self);
            break;
        case 11:
            put_word(self, &self->protect.alarm);
            put_word(self, &self->protect.err);
            self->reply_send(self);
            if (self->emergency_pin_mode == 2) {
                self->mcu->pin_low(self->drv->io[DRV_IO_STALL].num);
            }
            break;
        }
        return;
    }
    char (*words)[50] = arg;
    if (strcmp(words[1], "en") == 0) {
        if (strcmp(words[2], "0") == 0) {
            self->protect.report_en = 0;
            self->store->save_key(self->store, "protect_en");
        } else if (strcmp(words[2], "1") == 0) {
            self->protect.report_en = 1;
            self->store->save_key(self->store, "protect_en");
        }
    }
}
