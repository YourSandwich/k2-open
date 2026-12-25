/* mot_023 0x10a52, command 13 err_detail_data: for a frame only, the protection record with the current electrical
 * offset, phase order, offset error and id, sent byte by byte as one reply. GPLv3. */
#include "cmd.h"

void cmd_err_detail_data(Sys *self, void *arg)
{
    if (self->comm.from_frame == 1) {
        self->prot_rec.elec_offset = self->elec_offset;
        self->prot_rec.phase_order_invert = self->phase_order_invert;
        self->prot_rec.elec_offset_err_deg = self->elec_offset_err_deg;
        for (int i = 0; i < 8; i++) {
            self->prot_rec.id_1e[i] = self->id_1e[i];
        }
        const uint8_t *rec = (const uint8_t *)&self->prot_rec;
        for (unsigned j = 0; j < sizeof(ProtRec); j++) {
            self->comm.put(&self->comm, rec[j]);
        }
        self->reply_send(self);
    }
}
