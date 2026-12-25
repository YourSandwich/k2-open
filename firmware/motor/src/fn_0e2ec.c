/* mot_023 0xe2ec, sys+0xa20: once per boot (or after enc_reg_checked is cleared), with protection reports off,
 * reads seven encoder registers and writes back each one off its expected value; when it wrote any, it has the
 * encoder store them (cmd_c0, 6 s) and reads them again. GPLv3. */
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "drv.h"
#include "enc.h"
#include "mcu.h"
#include "sys.h"

/* Stock's frame from sp+4 on. read_reg stores n + 2 bytes at &rx (notes/issues/motor_control_wrapper.md, "The encoder
 * register read overruns its caller's buffer"): its two extra bytes land on unread_01 and the kept report_en. */
typedef struct {
    uint8_t rx;
    uint8_t unread_01;
    uint8_t report_en;
    uint8_t tx;
    uint8_t got[7];
    uint8_t unread_0b;
    uint8_t reg[7];
    uint8_t unread_13;
    uint8_t want[7];
} EncRegCheck;

_Static_assert(offsetof(EncRegCheck, report_en) == 2, "the read's third byte: stock's kept report_en");
_Static_assert(offsetof(EncRegCheck, tx) == 3, "tx: stock's sp+7");
_Static_assert(offsetof(EncRegCheck, got) == 4, "got: stock's sp+8");
_Static_assert(offsetof(EncRegCheck, reg) == 0xc, "reg: stock's sp+0x10");
_Static_assert(offsetof(EncRegCheck, want) == 0x14, "want: stock's sp+0x18");

void sys_enc_reg_check(Sys *self, uint16_t verbose, uint16_t reply)
{
    EncRegCheck f;
    uint8_t changed = 0;
    int i;

    (void)reply;
    if (self->enc_reg_checked != 0) {
        return;
    }
    f.report_en = self->protect.report_en;
    self->protect.report_en = 0;
    self->mcu->pin_low(self->drv->io[DRV_IO_PIN_138].num);
    self->mcu->delay_ms(self->mcu, 10);
    memset(f.got, 0, sizeof f.got);
    memcpy(f.reg, (const uint8_t[7]){0x08, 0x0d, 0x0e, 0x11, 0x12, 0xda, 0xea}, sizeof f.reg);
    memcpy(f.want, (const uint8_t[7]){0x0c, 0x01, 0x08, 0x05, 0xa0, 0x01, 0x01}, sizeof f.want);
    f.rx = 0;
    if (verbose != 0) {
        printf("Encoder ReadReg\r\n");
    }
    for (i = 0; i < 7; i++) {
        /* f's own bytes, not &f.rx: C defines the read's n + 2 stores only inside f. */
        self->enc->read_reg(self->enc, f.reg[i], (uint8_t *)&f, 1);
        f.got[i] = f.rx;
    }
    if (verbose != 0) {
        for (i = 0; i < 7; i++) {
            printf("%#x ", f.got[i]);
        }
        printf(" \r\n");
    }
    for (i = 0; i < 7; i++) {
        if (i == 2) {
            if (f.got[i] & 0x08) {
                continue;
            }
            f.tx = 0x58;
        } else if (i == 5 || i == 6) {
            if (f.got[i] & 0x01) {
                continue;
            }
            f.tx = f.got[i] | 0x01;
        } else {
            if (f.got[i] == f.want[i]) {
                continue;
            }
            f.tx = f.want[i];
        }
        self->enc->write_reg(self->enc, f.reg[i], &f.tx, 1);
        changed = 1;
    }
    if (changed) {
        if (verbose != 0) {
            printf("Encoder EEPROM write start\r\n");
        }
        self->enc->cmd_c0(self->enc);
        self->mcu->delay_ms(self->mcu, 6000);
        if (verbose != 0) {
            printf("Encoder EEPROM write finished!\r\n");
        }
        for (i = 0; i < 7; i++) {
            self->enc->read_reg(self->enc, f.reg[i], (uint8_t *)&f, 1);
            f.got[i] = f.rx;
        }
        if (verbose != 0) {
            for (i = 0; i < 7; i++) {
                printf("%#x ", f.got[i]);
            }
            printf(" \r\n");
        }
    }
    self->enc_reg_checked = 1;
    self->protect.report_en = f.report_en;
}
