/* mot_023 0x102a4, command 08 get: for a frame, value data[0] (0-0x12) as 4 bytes, low byte first, through the shared
 * buffer store_peek (above 0x12 it goes out unchanged); from the text shell pos_fdb, spd_fdb, encoder_fdb or adc,
 * printed. GPLv3. */
#include <stdio.h>
#include <string.h>
#include "cmd.h"
#include "ctrl.h"
#include "drv.h"
#include "enc.h"
#include "out.h"
#include "store.h"

void cmd_get(Sys *self, void *arg)
{
    if (self->comm.from_frame == 1) {
        switch (self->comm.data[0]) {
        case 0:
            store_peek.u = 0;
            break;
        case 1:
            store_peek.f = self->ctrl->pos.ref;
            break;
        case 2:
            store_peek.f = self->ctrl->spd.ref;
            break;
        case 3:
            store_peek.f = self->ctrl->cur.ref;
            break;
        case 4:
            store_peek.f = self->ctrl->cur_q.ref;
            break;
        case 5:
            store_peek.f = self->ctrl->pos.fdb;
            break;
        case 6:
            store_peek.f = self->ctrl->spd.fdb;
            break;
        case 7:
            store_peek.f = self->ctrl->cur.fdb;
            break;
        case 8:
            store_peek.f = self->ctrl->cur_q.fdb;
            break;
        case 9:
            store_peek.f = self->ctrl->ia_in;
            break;
        case 10:
            store_peek.f = self->ctrl->ib_in;
            break;
        case 11:
            store_peek.u = (uint32_t)self->pulse.pos;
            break;
        case 12:
            store_peek.u = self->pulse.correct_neg;
            break;
        case 13:
            store_peek.u = self->pulse.hold;
            break;
        case 14:
            store_peek.u = self->stalled;
            break;
        case 15:
            store_peek.u = (uint32_t)self->enc->raw;
            break;
        case 16:
            store_peek.u = (uint32_t)self->enc->position;
            break;
        case 17:
            store_peek.f = self->drv->mcu_temp;
            break;
        case 18:
            store_peek.f = self->drv->vbus_V;
            break;
        }
        /* Stock reloads each byte from store_peek after the cases merge (lbu at 0x1038c); volatile reads keep GCC from
         * forwarding the stored value into each of the cases. */
        const volatile uint8_t *peek = store_peek.b;
        self->comm.put(&self->comm, peek[0]);
        self->comm.put(&self->comm, peek[1]);
        self->comm.put(&self->comm, peek[2]);
        self->comm.put(&self->comm, peek[3]);
        self->reply_send(self);
        return;
    }
    char (*words)[50] = arg;
    if (strcmp(words[1], "pos_fdb") == 0) {
        sprintf(out_text, "%s\r\n", ftoa(self->angle_mech, 4));
        out_puts(out_text);
    } else if (strcmp(words[1], "spd_fdb") == 0) {
        sprintf(out_text, "%s\r\n", ftoa(self->ctrl->spd_fdb, 4));
        out_puts(out_text);
    } else if (strcmp(words[1], "encoder_fdb") == 0) {
        sprintf(out_text, "%ld\r\n", self->pos);
        out_puts(out_text);
    } else if (strcmp(words[1], "adc") == 0) {
        sprintf(out_text, "IaIb value: %d %d\r\n", self->drv->ia_raw, self->drv->ib_raw);
        out_puts(out_text);
        /* Stock prints the unsigned offsets as signed values. */
        sprintf(out_text, "IaIb offset: %d %d\r\n", (int16_t)self->drv->ia_offset, (int16_t)self->drv->ib_offset);
        out_puts(out_text);
    }
}
