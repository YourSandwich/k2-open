/* mot_023 0xbf18, sys+0x9f8: the stall handler: keeps a record of the moment (calibration, positions, angles, speed,
 * currents, supply, temperature, errors and the limit that was passed) in sys's stall_rec. GPLv3. */
#include <math.h>
#include "ctrl.h"
#include "drv.h"
#include "rvops.h"
#include "sys.h"

typedef union {
    float f;
    uint32_t u;
} Bits;

static void put4(uint8_t *dst, uint32_t v)
{
    dst[0] = v;
    dst[1] = v >> 8;
    dst[2] = v >> 16;
    dst[3] = v >> 24;
}

void sys_stall_record(Sys *self, float limit)
{
    StallRec *r = &self->stall_rec;
    Bits b;

    r->id_1e[0] = self->id_1e[0];
    r->id_1e[1] = self->id_1e[1];
    r->id_1e[2] = self->id_1e[2];
    r->id_1e[3] = self->id_1e[3];
    r->id_1e[4] = self->id_1e[4];
    r->id_1e[5] = self->id_1e[5];
    r->id_1e[6] = self->id_1e[6];
    r->id_1e[7] = self->id_1e[7];
    r->elec_offset = self->elec_offset;
    r->phase_order_invert = self->phase_order_invert;
    r->elec_offset_err_deg = self->elec_offset_err_deg;
    r->pos = self->pos;
    r->pos_prev = self->pos_prev;
    b.f = self->angle_mech;
    put4(r->angle_mech, b.u);
    b.f = self->spd_meas;
    put4(r->spd_meas, b.u);
    b.f = fabsf(self->ctrl->spd_fdb);
    put4(r->spd_fdb_abs, b.u);
    b.f = fabsf(self->ctrl->dq.id);
    put4(r->id_abs, b.u);
    b.f = fabsf(self->ctrl->dq.iq);
    put4(r->iq_abs, b.u);
    b.f = self->drv->vbus_V;
    put4(r->vbus_V, b.u);
    b.f = self->drv->mcu_temp;
    put4(r->mcu_temp, b.u);
    b.f = fabsf(self->ctrl->pos.e);
    put4(r->pos_e_abs, b.u);
    put4(r->pulse_delta_abs, abs_w(self->pulse.delta));
    b.f = limit;
    put4(r->limit, b.u);
}
