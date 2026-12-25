/* mot_023 0xc138, sys+0x9f4 (its blocks run on to 0xc442): when the protection bit is in mask_14, keeps a record of the
 * event in sys's prot_rec: the bit, calibration, positions, angles, speed, currents, supply, temperature, errors,
 * and the limits that belong to that bit. GPLv3. */
#include "ctrl.h"
#include "drv.h"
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

static void copy4(uint8_t *dst, const uint8_t *src)
{
    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];
    dst[3] = src[3];
}

void sys_protect_record(Sys *self, uint16_t bit)
{
    ProtRec *r = &self->prot_rec;
    Bits a;
    Bits b;

    /* The shifts use bit's low 5 bits, as stock's srl and sll do. */
    if (((self->protect.mask_14 >> (bit & 31)) & 1) == 0) {
        return;
    }
    r->bit = (1u << (bit & 31)) & self->protect.mask_14;
    copy4(r->pos, (const uint8_t *)&self->pos);
    copy4(r->pos + 4, (const uint8_t *)&self->pos_prev);
    a.f = self->angle_mech;
    put4(r->angle_mech, a.u);
    a.f = self->spd_meas;
    put4(r->spd_meas, a.u);
    a.f = self->ctrl->spd_fdb;
    put4(r->spd_fdb, a.u);
    a.f = self->ctrl->dq.id;
    put4(r->id, a.u);
    a.f = self->ctrl->dq.iq;
    put4(r->iq, a.u);
    a.f = self->drv->vbus_V;
    put4(r->vbus_V, a.u);
    a.f = self->drv->mcu_temp;
    put4(r->mcu_temp, a.u);
    a.f = self->ctrl->pos.e;
    put4(r->pos_e, a.u);
    copy4(r->pulse_delta, (const uint8_t *)&self->pulse.delta);
    r->elec_offset = self->elec_offset;
    r->phase_order_invert = self->phase_order_invert;
    r->elec_offset_err_deg = self->elec_offset_err_deg;
    copy4(r->id_1e, self->id_1e);
    copy4(r->id_1e + 4, self->id_1e + 4);
    switch (bit) {
    case 0:
        copy4(r->value, (const uint8_t *)&self->protect.limit_counts_0c);
        copy4(r->value + 4, (const uint8_t *)&self->protect.limit_counts_10);
        break;
    case 2:
        a.f = self->protect.peak_overcurrent_A;
        put4(r->value, a.u);
        break;
    case 3:
        a.f = self->protect.continuous_overcurrent_A;
        b.f = self->protect.continuous_overcurrent_time_s;
        put4(r->value, a.u);
        put4(r->value + 4, b.u);
        break;
    case 5:
        a.f = self->protect.speed_over_limit_rad_s;
        b.f = self->protect.speed_over_limit_time_s;
        put4(r->value, a.u);
        put4(r->value + 4, b.u);
        break;
    case 6:
        a.f = self->protect.limit_80;
        b.f = self->protect.limit_84;
        put4(r->value, a.u);
        put4(r->value + 4, b.u);
        break;
    case 7:
        a.f = self->protect.limit_88;
        put4(r->value, a.u);
        break;
    case 8:
        a.f = self->protect.pos_tracking_error_maximum_rad;
        b.f = self->protect.pos_tracking_error_time_s;
        put4(r->value, a.u);
        put4(r->value + 4, b.u);
        break;
    default:
        break;
    }
}
