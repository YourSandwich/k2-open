/* mot_023 0xd93a, sys+0xa54: loads the parameters at boot: the flash key (retried), the stored parameter version
 * against the built-in one (a new major resets, a new minor keeps the calibration), then the calibration header
 * kept with the chip id; ends with the timing and the parameters applied. GPLv3. */
#include <math.h>
#include <string.h>
#include "ctrl.h"
#include "enc.h"
#include "mcu.h"
#include "rvops.h"
#include "store.h"
#include "sys.h"

static void params_keep_calibration(Sys *self)
{
    self->store->load_key(self->store, "elec_offset");
    self->store->load_key(self->store, "elec_offset_err_deg");
    self->store->load_key(self->store, "phase_order_invert");
}

static void params_reset(Sys *self, uint16_t built_in, uint16_t stored)
{
    self->use_default_param = 0;
    if (built_in >> 8 == stored >> 8) {
        params_keep_calibration(self);
    }
    self->store->save_all(self->store);
}

void sys_params_load(Sys *self)
{
    uint16_t tries = 0, built_in, stored;
    uint8_t header_bad, valid;
    StoreHdr *rec;

    self->store->init(self->store);
    do {
        self->store->load_key(self->store, "flash_key");
        self->mcu->delay_ms(self->mcu, 10);
        if (self->store->flash_key == self->store->u16_06) {
            break;
        }
        tries++;
    } while (tries < self->flash_key_write_retries_num);
    if (tries == self->flash_key_write_retries_num) {
        self->store->flash_key = self->store->u16_06;
        params_keep_calibration(self);
        self->store->save_all(self->store);
    } else {
        built_in = self->store->flash_param_version;
        self->store->load_key(self->store, "flash_param_version");
        stored = self->store->flash_param_version;
        self->store->flash_param_version = built_in;
        if (built_in != stored) {
            params_reset(self, built_in, stored);
        } else if (self->store->flashmg_checksum_restore_en != 0 && self->store->verify(self->store) == 0) {
            params_reset(self, built_in, stored);
        } else {
            self->store->load_key(self->store, "use_default_param");
            if (self->use_default_param != 0) {
                params_reset(self, built_in, stored);
            } else {
                self->store->load_all(self->store);
            }
        }
    }

    header_bad = self->store->hdr_check(self->store);
    rec = self->store->hdr_read(self->store, &self->store->hdr_ram);
    if (rec->phase_order_invert <= 1
        && fabsf(rec->elec_offset)
               < (float)div_w((int32_t)((uint32_t)self->enc->counts_per_turn * 2u), self->motor->pole_pairs)
        && rec->elec_offset_err_deg < 360.0f) {
        valid = self->calib_valid(self);
        if (header_bad == 0) {
            memcpy(self->id_1e, rec->uuid, sizeof self->id_1e);
            if (valid == 0) {
                self->phase_order_invert = rec->phase_order_invert;
                self->elec_offset = rec->elec_offset;
                self->elec_offset_err_deg = rec->elec_offset_err_deg;
                self->store->save_all(self->store);
            }
            sys_timing_update(self);
            sys_params_apply(self);
            return;
        }
    } else {
        valid = self->calib_valid(self);
        if (header_bad == 0) {
            memcpy(self->id_1e, rec->uuid, sizeof self->id_1e);
            sys_timing_update(self);
            sys_params_apply(self);
            return;
        }
    }
    memcpy(rec->uuid, self->id_1e, sizeof rec->uuid);
    if (valid != 0) {
        rec->phase_order_invert = self->phase_order_invert;
        rec->elec_offset = self->elec_offset;
        rec->elec_offset_err_deg = self->elec_offset_err_deg;
        self->store->hdr_write(self->store, rec);
    }
    sys_timing_update(self);
    sys_params_apply(self);
}
