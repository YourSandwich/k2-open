/* mot_023 0x10af6, command 14 cut_detail_data: for a frame only, the stall record with the current electrical offset,
 * phase order, offset error and id, sent byte by byte as one reply. GPLv3. */
#include "cmd.h"

void cmd_cut_detail_data(Sys *self, void *arg)
{
    if (self->comm.from_frame == 1) {
        self->stall_rec.elec_offset = self->elec_offset;
        self->stall_rec.phase_order_invert = self->phase_order_invert;
        self->stall_rec.elec_offset_err_deg = self->elec_offset_err_deg;
        for (int i = 0; i < 8; i++) {
            self->stall_rec.id_1e[i] = self->id_1e[i];
        }
        const uint8_t *rec = (const uint8_t *)&self->stall_rec;
        for (unsigned j = 0; j < sizeof(StallRec); j++) {
            self->comm.put(&self->comm, rec[j]);
        }
        self->reply_send(self);
    }
}
