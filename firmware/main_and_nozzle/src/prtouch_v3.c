// Pressure probing (prtouch v3) of the K2 Plus nozzle MCU images, rebuilt from the closed src/prtouch_v3.o of
// CrealityOfficial/K2_Series_Klipper (notes/protocol/nozzle_firmware.md, "The closed parts"); every name, type and
// constant is the object's own, from its DWARF, and the statements follow its LTO bytecode and code.
#include <math.h> // fabs
#include <string.h> // memset
#include "board/gpio.h" // gpio_out_write
#include "board/misc.h" // timer_read_time
#include "command.h" // DECL_COMMAND

#define PRTOUCH_V3_VERSION 71
#define KLIPPY_PACK_SIZE 64
#define KLIPPY_ZIP_SIZE 42
#define PRES_SEN_CNT 4
#define PRES_BUF_LEN 64
#define PRES_HFT_LEN (PRES_BUF_LEN / 4 + 5)
#define ABS(v) ((v) > 0 ? (v) : -(v))
#define STEP_BUF_LEN PRES_BUF_LEN

typedef struct {
    uint32_t last_tick;
} syst_dly;

typedef struct {
    int32_t lst_data;
    uint32_t idx_tile;
    uint32_t idx_data;
    uint8_t *buf_data;
    uint8_t out_data[80];
    uint8_t tmp_data[KLIPPY_PACK_SIZE];
} syst_zip;

typedef struct {
    uint32_t dly_tick[PRES_SEN_CNT];
    int32_t sum_hftr[PRES_SEN_CNT];
    uint32_t sta_regs[PRES_SEN_CNT];
    uint32_t reg_vals[PRES_SEN_CNT];
    uint32_t buf_indx[PRES_SEN_CNT];
    uint32_t buf_tick[PRES_SEN_CNT][PRES_BUF_LEN];
    int32_t buf_data[PRES_SEN_CNT][PRES_BUF_LEN];
    int32_t ftr_data[PRES_SEN_CNT][PRES_BUF_LEN];
    int32_t buf_hftr[PRES_SEN_CNT][PRES_HFT_LEN];
} pres_buf;

typedef struct {
    uint32_t oid;
    uint32_t use_adcx;
    uint32_t sen_cont;
    uint32_t cfg_regs;
    uint32_t tri_chxs;
    pres_buf buf_pres;
    syst_dly dly_pres;
    syst_zip zip_tick[PRES_SEN_CNT];
    syst_zip zip_data[PRES_SEN_CNT];
    uint32_t acq_tick;
    uint32_t ned_tftr;
    uint32_t ned_hftr;
    float ned_lftr;
    int32_t min_hold;
    int32_t max_hold;
    int32_t add_hold;
    uint32_t lmt_dead;
    uint32_t sdx_pin_val[PRES_SEN_CNT];
    struct gpio_out swp_out_pin;
    struct gpio_in swp_in_pin;
    struct gpio_adc adc_pin[PRES_SEN_CNT];
    struct gpio_out clk_pin[PRES_SEN_CNT];
    struct gpio_in sdi_pin[PRES_SEN_CNT];
    struct gpio_out sdo_pin[PRES_SEN_CNT];
} pres_cfg;

typedef struct {
    uint32_t buf_tick[STEP_BUF_LEN];
    int32_t buf_zpos[STEP_BUF_LEN];
} step_buf;

typedef struct {
    uint32_t oid;
    uint32_t oid_xyzs[3];
    uint32_t acq_tick;
    syst_dly dly_step;
    step_buf buf_step;
    struct gpio_in swp_pin;
} step_cfg;

typedef struct {
    uint32_t oid;
    uint32_t oid_estp;
    uint32_t acq_tick;
    uint32_t cfg_regs;
    syst_zip zip_tick[PRES_SEN_CNT];
    syst_zip zip_data[PRES_SEN_CNT];
    syst_zip zip_espd[PRES_SEN_CNT];
    syst_dly dly_apax;
    uint32_t acc_cont;
} apax_cfg;

pres_cfg pr_pres = {0};
step_cfg pr_step = {0};
apax_cfg pr_apax = {0};

uint8_t
prtouch_ck_delay(syst_dly *dly, uint32_t dly_tick)
{
    uint32_t now_tick = timer_read_time();
    uint32_t ivt_tick = now_tick > dly->last_tick ? now_tick - dly->last_tick : now_tick;

    if (ivt_tick >= dly_tick) {
        dly->last_tick = now_tick;
        return 1;
    }
    return 0;
}

uint32_t
prtouch_tick_intv_ms(uint32_t last_tick, uint32_t now_tick)
{
    uint32_t ivt_tick = now_tick > last_tick ? now_tick - last_tick : now_tick;

    return ivt_tick;
}

void
prtouch_delay_us(uint32_t us)
{
    for (int i = 0; i < us; i++) {
        volatile uint32_t j = 10;

        while (j)
            j--;
    }
}

void
prtouch_reset_zip(syst_zip *zip)
{
    zip->idx_tile = zip->lst_data = zip->idx_data = 0;
    zip->buf_data = zip->out_data + 16;
    memset(zip->out_data, 0, sizeof(zip->out_data));
}

uint32_t
prtouch_write_zip(syst_zip *zip, int32_t data)
{
    uint32_t oft_tile = (zip->idx_tile >> 2) + 1;

    if (data == (int32_t)0x80000000)
        return zip->idx_data + oft_tile + 1;
    int32_t oft = data - zip->lst_data;
    uint32_t oft_len = (oft >= -128 && oft <= 127) ? 1 : (oft >= -32768 && oft <= 32767) ? 2
        : (oft >= -8388608 && oft <= 8388607) ? 3 : 4;
    memcpy(zip->buf_data + zip->idx_data, &oft, oft_len);
    zip->buf_data[-oft_tile] |= (oft_len - 1) << ((zip->idx_tile & 3) << 1);
    zip->idx_data += oft_len;
    zip->idx_tile++;
    zip->lst_data = data;
    return zip->idx_data + oft_tile + 1;
}

uint8_t *
prtouch_read_zip(syst_zip *zip)
{
    uint32_t oft_tile = ((zip->idx_tile + 3) >> 2) + (zip->idx_tile == 0 ? 1 : 0);
    uint8_t *ptr = zip->buf_data - oft_tile - 1;

    *ptr = zip->idx_tile;
    memcpy(zip->tmp_data, ptr, (zip->idx_tile >> 2) + zip->idx_data + 2);
    prtouch_reset_zip(zip);
    return zip->tmp_data;
}

uint32_t
pres_csx_w_cfg(int32_t ch, uint32_t cfg_regs)
{
    gpio_out_write(pr_pres.clk_pin[ch], 0);
    prtouch_delay_us(1);
    if (gpio_in_read(pr_pres.sdi_pin[ch])
        && prtouch_tick_intv_ms(pr_pres.buf_pres.dly_tick[ch], timer_read_time()) < 14400000)
        return 0x80000000;
    pr_pres.buf_pres.dly_tick[ch] = timer_read_time();
    prtouch_delay_us(1);
    uint32_t data = 0;
    for (int i = 0; i < 29; i++) {
        gpio_out_write(pr_pres.clk_pin[ch], 1);
        prtouch_delay_us(1);
        data = (data << 1) + (gpio_in_read(pr_pres.sdi_pin[ch]) & 1);
        gpio_out_write(pr_pres.clk_pin[ch], 0);
        prtouch_delay_us(1);
    }
    data >>= 5;
    data |= data & 0x800000 ? 0xFF000000 : 0;
    pr_pres.sdo_pin[ch] = gpio_out_setup(pr_pres.sdx_pin_val[ch], 0);
    for (int i = 0; i < 7; i++) {
        gpio_out_write(pr_pres.clk_pin[ch], 1);
        prtouch_delay_us(1);
        gpio_out_write(pr_pres.sdo_pin[ch], ((0x65 << i) >> 6) & 1);
        prtouch_delay_us(1);
        gpio_out_write(pr_pres.clk_pin[ch], 0);
        prtouch_delay_us(1);
    }
    gpio_out_write(pr_pres.clk_pin[ch], 1);
    prtouch_delay_us(1);
    gpio_out_write(pr_pres.clk_pin[ch], 0);
    prtouch_delay_us(1);
    for (int i = 0; i < 8; i++) {
        gpio_out_write(pr_pres.clk_pin[ch], 1);
        prtouch_delay_us(1);
        gpio_out_write(pr_pres.sdo_pin[ch], ((cfg_regs << i) >> 7) & 1);
        prtouch_delay_us(1);
        gpio_out_write(pr_pres.clk_pin[ch], 0);
        prtouch_delay_us(1);
    }
    pr_pres.sdi_pin[ch] = gpio_in_setup(pr_pres.sdx_pin_val[ch], 1);
    gpio_out_write(pr_pres.clk_pin[ch], 1);
    prtouch_delay_us(1);
    gpio_out_write(pr_pres.clk_pin[ch], 0);
    prtouch_delay_us(1);
    pr_pres.buf_pres.dly_tick[ch] = timer_read_time();
    return data;
}

uint32_t
pres_csx_r_cfg(uint32_t ch, uint32_t *r_reg)
{
    *r_reg = 0;
    gpio_out_write(pr_pres.clk_pin[ch], 0);
    prtouch_delay_us(1);
    if (gpio_in_read(pr_pres.sdi_pin[ch])
        && prtouch_tick_intv_ms(pr_pres.buf_pres.dly_tick[ch], timer_read_time()) < 14400000)
        return 0x80000000;
    pr_pres.buf_pres.dly_tick[ch] = timer_read_time();
    prtouch_delay_us(1);
    uint32_t data = 0;
    for (int i = 0; i < 29; i++) {
        gpio_out_write(pr_pres.clk_pin[ch], 1);
        prtouch_delay_us(1);
        data = (data << 1) + (gpio_in_read(pr_pres.sdi_pin[ch]) & 1);
        gpio_out_write(pr_pres.clk_pin[ch], 0);
        prtouch_delay_us(1);
    }
    data >>= 5;
    data |= data & 0x800000 ? 0xFF000000 : 0;
    pr_pres.sdo_pin[ch] = gpio_out_setup(pr_pres.sdx_pin_val[ch], 0);
    for (int i = 0; i < 7; i++) {
        gpio_out_write(pr_pres.clk_pin[ch], 1);
        prtouch_delay_us(1);
        gpio_out_write(pr_pres.sdo_pin[ch], ((0x56 << i) >> 6) & 1);
        prtouch_delay_us(1);
        gpio_out_write(pr_pres.clk_pin[ch], 0);
        prtouch_delay_us(1);
    }
    gpio_out_write(pr_pres.clk_pin[ch], 1);
    prtouch_delay_us(1);
    gpio_out_write(pr_pres.clk_pin[ch], 0);
    prtouch_delay_us(1);
    pr_pres.sdi_pin[ch] = gpio_in_setup(pr_pres.sdx_pin_val[ch], 1);
    for (int i = 0; i < 8; i++) {
        gpio_out_write(pr_pres.clk_pin[ch], 1);
        prtouch_delay_us(1);
        gpio_out_write(pr_pres.clk_pin[ch], 0);
        prtouch_delay_us(1);
        *r_reg |= gpio_in_read(pr_pres.sdi_pin[ch]) << (7 - i);
    }
    gpio_out_write(pr_pres.clk_pin[ch], 1);
    prtouch_delay_us(1);
    gpio_out_write(pr_pres.clk_pin[ch], 0);
    prtouch_delay_us(1);
    pr_pres.buf_pres.dly_tick[ch] = timer_read_time();
    return data;
}

uint32_t
pres_get_datas(int32_t ch)
{
    if (pr_pres.use_adcx) {
        uint32_t tick_us_cnt = 0;

        while (gpio_adc_sample(pr_pres.adc_pin[ch]) && tick_us_cnt++ < 501)
            prtouch_delay_us(1);
        return gpio_adc_read(pr_pres.adc_pin[ch]);
    }
    if (!pr_pres.use_adcx) {
        uint32_t data = 0;

        gpio_out_write(pr_pres.clk_pin[ch], 0);
        prtouch_delay_us(1);
        if (gpio_in_read(pr_pres.sdi_pin[ch])
            && prtouch_tick_intv_ms(pr_pres.buf_pres.dly_tick[ch], timer_read_time()) < 600000)
            return 0x80000000;
        pr_pres.buf_pres.dly_tick[ch] = timer_read_time();
        prtouch_delay_us(1);
        for (int i = 0; i < 27; i++) {
            gpio_out_write(pr_pres.clk_pin[ch], 1);
            prtouch_delay_us(1);
            data = (data << 1) + (gpio_in_read(pr_pres.sdi_pin[ch]) & 1);
            gpio_out_write(pr_pres.clk_pin[ch], 0);
            prtouch_delay_us(1);
        }
        data >>= 3;
        return data | (data & 0x800000 ? 0xFF000000 : 0);
    }
    // Unreachable: the two tests above cover use_adcx. Stock's IR has no such path; its source form here is unknown.
    return 0;
}

// Each DECL_COMMAND precedes its handler as in stock: .compile_time_request keeps the definition order.
DECL_COMMAND(command_config_prtouch_pres, "config_prtouch_pres oid=%c idx=%c swp_pin=%u clk_pin=%u sdo_pin=%u");
void
command_config_prtouch_pres(uint32_t *args)
{
    pr_pres.oid = args[0];
    pr_pres.sen_cont = args[1] + 1;
    pr_pres.swp_in_pin = gpio_in_setup(args[2], 0);
    pr_pres.swp_out_pin = gpio_out_setup(args[2], 1);
    pr_pres.use_adcx = args[3] == args[4];
    if (pr_pres.use_adcx) {
        pr_pres.adc_pin[args[1]] = gpio_adc_setup(args[3]);
    } else {
        pr_pres.clk_pin[args[1]] = gpio_out_setup(args[3], 1);
        pr_pres.sdx_pin_val[args[1]] = args[4];
        pr_pres.sdi_pin[args[1]] = gpio_in_setup(args[4], 1);
    }
    sendf("ack_prtouch oid=%c err=%c expar0=%u expar1=%u", pr_pres.oid, 0, 0, 0);
}

DECL_COMMAND(command_start_prtouch_pres, "start_prtouch_pres oid=%c cfg_regs=%c acq_tick=%u ned_tftr=%c"
             " ned_hftr=%c ned_lftr=%u min_hold=%i max_hold=%i add_hold=%i lmt_dead=%u");
void
command_start_prtouch_pres(uint32_t *args)
{
    pr_pres.cfg_regs = args[1];
    pr_pres.acq_tick = args[2];
    pr_pres.ned_tftr = args[3];
    pr_pres.ned_hftr = args[4];
    pr_pres.ned_lftr = args[5] / 1000.0f;
    pr_pres.min_hold = args[6];
    pr_pres.max_hold = args[7];
    pr_pres.add_hold = args[8];
    pr_pres.lmt_dead = args[9] < PRES_BUF_LEN ? PRES_BUF_LEN : args[9];
    pr_pres.tri_chxs = 0;
    pr_pres.dly_pres.last_tick = timer_read_time();
    for (int i = 0; i < PRES_SEN_CNT; i++)
        prtouch_reset_zip(&pr_pres.zip_tick[i]);
    for (int i = 0; i < PRES_SEN_CNT; i++)
        prtouch_reset_zip(&pr_pres.zip_data[i]);
    memset(&pr_pres.buf_pres, 0, sizeof(pr_pres.buf_pres));
    for (int i = 0; i < pr_pres.sen_cont; i++)
        pr_pres.buf_pres.dly_tick[i] = timer_read_time();
    gpio_out_write(pr_pres.swp_out_pin, 1);
    sendf("ack_prtouch oid=%c err=%c expar0=%u expar1=%u", pr_pres.oid, 0, PRES_BUF_LEN, 0);
}

DECL_COMMAND(command_stop_prtouch_pres, "stop_prtouch_pres oid=%c sta_swap=%c");
void
command_stop_prtouch_pres(uint32_t *args)
{
    pr_pres.acq_tick = 0;
    sendf("ack_prtouch oid=%c err=%c expar0=%u expar1=%u", pr_pres.oid, 0, 0, PRTOUCH_V3_VERSION);
    gpio_out_write(pr_pres.swp_out_pin, args[1]);
}

DECL_COMMAND(command_read_prtouch_pres, "read_prtouch_pres oid=%c is_src=%c ch=%c idx=%c len=%c");
void
command_read_prtouch_pres(uint32_t *args)
{
    static syst_zip zip_tick, zip_data;

    if (args[1] > 1) {
        sendf("resault_prtouch_pres oid=%c tri_chxs=%c buf_len=%c ch=%c idx=%c len=%c ticks=%.*s datas=%.*s",
              pr_pres.oid, pr_pres.tri_chxs, PRES_BUF_LEN, 0, 0, 0, 0, NULL, 0, NULL);
        return;
    }
    int32_t ch = args[2], idx = args[3], i = idx, len = idx + args[4] > PRES_BUF_LEN ? PRES_BUF_LEN - idx : args[4];
    uint32_t *tmp_tick = pr_pres.buf_pres.buf_tick[ch];
    int32_t *tmp_data = args[1] ? pr_pres.buf_pres.buf_data[ch] : pr_pres.buf_pres.ftr_data[ch];

    prtouch_reset_zip(&zip_tick);
    prtouch_reset_zip(&zip_data);
    int32_t cnt_ticks = 0, cnt_datas = 0;
    for (; i < idx + len; i++) {
        cnt_ticks = prtouch_write_zip(&zip_tick, tmp_tick[i]);
        cnt_datas = prtouch_write_zip(&zip_data, tmp_data[i]);
        if (cnt_ticks + cnt_datas >= KLIPPY_ZIP_SIZE)
            break;
    }
    // Stock's len: one more than the samples packed when the loop runs to its end (notes/issues/mcu_firmware.md).
    sendf("resault_prtouch_pres oid=%c tri_chxs=%c buf_len=%c ch=%c idx=%c len=%c ticks=%.*s datas=%.*s",
          pr_pres.oid, pr_pres.tri_chxs, PRES_BUF_LEN, ch, idx, i - idx + 1,
          cnt_ticks, prtouch_read_zip(&zip_tick), cnt_datas, prtouch_read_zip(&zip_data));
}

void
pres_hftr_cal(int32_t *ftr_data, int32_t ftr_len)
{
    int32_t abs_data[5] = {0}, min_idx = 0, min_val = 0x00FFFFFF;

    for (int i = 0; i < ftr_len; i++)
        abs_data[i] = ABS(ftr_data[i] - ftr_data[-1]);
    for (int j = 0; j < ftr_len; j++) {
        min_idx = abs_data[j] < min_val ? j : min_idx;
        min_val = abs_data[j] < min_val ? abs_data[j] : min_val;
    }
    ftr_data[0] = ftr_data[min_idx];
}

uint8_t
pres_tri_check(int32_t ch, uint32_t tick, int32_t data)
{
    pr_pres.tri_chxs = 0;
    for (int j = 1; j < PRES_BUF_LEN; j++) {
        pr_pres.buf_pres.buf_tick[ch][j - 1] = pr_pres.buf_pres.buf_tick[ch][j];
        pr_pres.buf_pres.buf_data[ch][j - 1] = pr_pres.buf_pres.buf_data[ch][j];
        pr_pres.buf_pres.ftr_data[ch][j - 1] = pr_pres.buf_pres.ftr_data[ch][j];
    }
    pr_pres.buf_pres.buf_tick[ch][PRES_BUF_LEN - 1] = tick;
    pr_pres.buf_pres.buf_data[ch][PRES_BUF_LEN - 1] = data;
    pr_pres.buf_pres.ftr_data[ch][PRES_BUF_LEN - 1] = data;
    pr_pres.buf_pres.buf_indx[ch]++;

    int32_t *ftr_data = pr_pres.buf_pres.ftr_data[ch];

    if (pr_pres.ned_hftr) {
        pr_pres.buf_pres.sum_hftr[ch] -= pr_pres.buf_pres.buf_hftr[ch][0];
        for (int j = 1; j < PRES_HFT_LEN; j++)
            pr_pres.buf_pres.buf_hftr[ch][j - 1] = pr_pres.buf_pres.buf_hftr[ch][j];
        // Stock feeds sample 20 of the window here, not the newest (notes/issues/mcu_firmware.md).
        pr_pres.buf_pres.buf_hftr[ch][PRES_HFT_LEN - 1] = pr_pres.buf_pres.buf_data[ch][PRES_HFT_LEN - 1];
        pr_pres.buf_pres.sum_hftr[ch] += pr_pres.buf_pres.buf_hftr[ch][15];
        pres_hftr_cal(&pr_pres.buf_pres.buf_hftr[ch][16], 5);
        ftr_data[PRES_BUF_LEN - 1] -= pr_pres.buf_pres.sum_hftr[ch] / 16;
    }
    if (pr_pres.ned_tftr)
        pres_hftr_cal(&ftr_data[PRES_BUF_LEN - 5], 5);
    if (fabs(pr_pres.ned_lftr) > 0.001 && pr_pres.buf_pres.buf_indx[ch] > 5)
        ftr_data[PRES_BUF_LEN - 5] = pr_pres.ned_lftr * ftr_data[PRES_BUF_LEN - 5]
            + ftr_data[PRES_BUF_LEN - 6] * (1 - pr_pres.ned_lftr);
    if (pr_pres.buf_pres.buf_indx[ch] < pr_pres.lmt_dead)
        return pr_pres.tri_chxs;

    if (pr_pres.use_adcx) {
        int is_cnt = 0;

        for (int j = 0; j < pr_pres.min_hold; j++)
            is_cnt += ftr_data[PRES_BUF_LEN - 1 - j] >= pr_pres.max_hold;
        pr_pres.tri_chxs |= is_cnt == pr_pres.min_hold ? 1 << ch : 0;
    }
    if (!pr_pres.use_adcx) {
        int32_t chk_data[5] = {0};

        for (int j = 0; j < 5; j++)
            chk_data[j] = ftr_data[PRES_BUF_LEN - 5 + j];
        for (int i = 1; i < 3; i++)
            pres_hftr_cal(chk_data + i, 3);
        if (ftr_data[0] > ftr_data[PRES_BUF_LEN - 1])
            for (int i = 0; i < 5; i++)
                chk_data[i] = -chk_data[i];
        if (chk_data[4] < chk_data[3] || chk_data[3] < chk_data[2])
            return pr_pres.tri_chxs;
        for (int i = 0; i < 3; i++)
            if (chk_data[4 - i] < pr_pres.min_hold + (2 - i) * pr_pres.add_hold)
                return pr_pres.tri_chxs;
        for (int i = 0; i < PRES_BUF_LEN - 3; i++)
            if (chk_data[2] < ftr_data[i])
                return pr_pres.tri_chxs;
        pr_pres.tri_chxs |= 1 << ch;
    }
    return pr_pres.tri_chxs;
}

void
prtouch_pres_task(void)
{
    if (!pr_pres.acq_tick)
        return;
    if (pr_pres.use_adcx && !prtouch_ck_delay(&pr_pres.dly_pres, pr_pres.acq_tick))
        return;
    uint32_t tick = timer_read_time(), tri_chs = 0;
    for (uint32_t i = 0, data = 0; i < pr_pres.sen_cont && pr_pres.acq_tick; i++) {
        tick = timer_read_time();
        if (!pr_pres.use_adcx && pr_pres.buf_pres.reg_vals[i] != pr_pres.cfg_regs
            && pr_pres.buf_pres.sta_regs[i] % 2 == 0) {
            data = pres_csx_w_cfg(i, pr_pres.cfg_regs);
            pr_pres.buf_pres.sta_regs[i] += data != 0;
        } else if (!pr_pres.use_adcx && pr_pres.buf_pres.reg_vals[i] != pr_pres.cfg_regs
                   && pr_pres.buf_pres.sta_regs[i] % 2 == 1) {
            data = pres_csx_r_cfg(i, &pr_pres.buf_pres.reg_vals[i]);
            pr_pres.buf_pres.sta_regs[i] += data != 0;
        } else {
            data = pres_get_datas(i);
        }
        if (data == 0x80000000)
            continue;
        if (pr_pres.min_hold == pr_pres.max_hold) {
            int32_t cnt_tick = prtouch_write_zip(&pr_pres.zip_tick[i], tick);
            int32_t cnt_data = prtouch_write_zip(&pr_pres.zip_data[i], data);

            if (cnt_tick + cnt_data < KLIPPY_ZIP_SIZE)
                continue;
            sendf("resault_prtouch_pres oid=%c tri_chxs=%c buf_len=%c ch=%c idx=%c len=%c ticks=%.*s"
                  " datas=%.*s", pr_pres.oid, pr_pres.tri_chxs, 63, i, 0, 0,
                  cnt_tick, prtouch_read_zip(&pr_pres.zip_tick[i]),
                  cnt_data, prtouch_read_zip(&pr_pres.zip_data[i]));
            prtouch_reset_zip(&pr_pres.zip_tick[i]);
            prtouch_reset_zip(&pr_pres.zip_data[i]);
        } else {
            tri_chs |= pres_tri_check(i, tick, data);
        }
    }
    if (pr_pres.min_hold == pr_pres.max_hold || !tri_chs)
        return;
    pr_pres.acq_tick = 0;
    gpio_out_write(pr_pres.swp_out_pin, 0);
}

DECL_COMMAND(command_config_prtouch_step, "config_prtouch_step oid=%c oid_xstp=%u oid_ystp=%u oid_zstp=%u"
             " swp_pin=%u");
void
command_config_prtouch_step(uint32_t *args)
{
    pr_step.oid = args[0];
    for (int i = 0; i < 3; i++)
        pr_step.oid_xyzs[i] = args[1 + i];
    pr_step.swp_pin = gpio_in_setup(args[4], 1);
    sendf("ack_prtouch oid=%c err=%c expar0=%u expar1=%u", pr_step.oid, 0, 0, 0);
}

DECL_COMMAND(command_start_prtouch_step, "start_prtouch_step oid=%c aqc_tick=%u");
void
command_start_prtouch_step(uint32_t *args)
{
    pr_step.acq_tick = args[1];
    memset(&pr_step.buf_step, 0, sizeof(pr_step.buf_step));
    pr_step.dly_step.last_tick = timer_read_time();
    sendf("ack_prtouch oid=%c err=%c expar0=%u expar1=%u", pr_step.oid, 0, 0, 0);
}

DECL_COMMAND(command_stop_prtouch_step, "stop_prtouch_step oid=%c");
void
command_stop_prtouch_step(uint32_t *args)
{
    pr_step.acq_tick = 0;
    sendf("ack_prtouch oid=%c err=%c expar0=%u expar1=%u", pr_step.oid, 0, gpio_in_read(pr_step.swp_pin),
          PRTOUCH_V3_VERSION);
}

DECL_COMMAND(command_read_prtouch_step, "read_prtouch_step oid=%c idx=%c len=%c");
void
command_read_prtouch_step(uint32_t *args)
{
    static syst_zip zip_tick, zip_data;
    int32_t idx = args[1], i = idx;
    int32_t len = idx + args[2] > STEP_BUF_LEN ? STEP_BUF_LEN - idx : args[2];

    prtouch_reset_zip(&zip_tick);
    prtouch_reset_zip(&zip_data);
    int32_t cnt_ticks = 0, cnt_datas = 0;
    for (; i < idx + len; i++) {
        cnt_ticks = prtouch_write_zip(&zip_tick, pr_step.buf_step.buf_tick[i]);
        cnt_datas = prtouch_write_zip(&zip_data, pr_step.buf_step.buf_zpos[i]);
        if (cnt_ticks + cnt_datas >= KLIPPY_ZIP_SIZE)
            break;
    }
    sendf("resault_prtouch_step oid=%c buf_len=%c idx=%c len=%c ticks=%.*s datas=%.*s", pr_step.oid,
          STEP_BUF_LEN, idx, i - idx + 1, cnt_ticks, prtouch_read_zip(&zip_tick),
          cnt_datas, prtouch_read_zip(&zip_data));
}

DECL_COMMAND(command_cont_prtouch_step, "cont_prtouch_step oid=%c");
void
command_cont_prtouch_step(uint32_t *args)
{
    extern int32_t step_prtouch_get_cnt(int32_t);

    sendf("resault_prtouch_step_cnt oid=%c cnt_x=%i cnt_y=%i cnt_z=%i", pr_step.oid,
          step_prtouch_get_cnt(pr_step.oid_xyzs[0]), step_prtouch_get_cnt(pr_step.oid_xyzs[1]),
          step_prtouch_get_cnt(pr_step.oid_xyzs[2]));
}

void
prtouch_step_task(void)
{
    extern int32_t step_prtouch_get_pos_v65(int32_t);

    if (!pr_step.acq_tick)
        return;
    if (!prtouch_ck_delay(&pr_step.dly_step, pr_step.acq_tick) && gpio_in_read(pr_step.swp_pin))
        return;
    for (int i = 0; i < STEP_BUF_LEN - 1; i++) {
        pr_step.buf_step.buf_tick[i] = pr_step.buf_step.buf_tick[i + 1];
        pr_step.buf_step.buf_zpos[i] = pr_step.buf_step.buf_zpos[i + 1];
    }
    pr_step.buf_step.buf_tick[STEP_BUF_LEN - 1] = timer_read_time();
    pr_step.buf_step.buf_zpos[STEP_BUF_LEN - 1] = step_prtouch_get_pos_v65(pr_step.oid_xyzs[2]);
    pr_step.acq_tick = gpio_in_read(pr_step.swp_pin) ? pr_step.acq_tick : 0;
}

DECL_COMMAND(command_config_prtouch_apax, "config_prtouch_apax oid=%c oid_estp=%c");
void
command_config_prtouch_apax(uint32_t *args)
{
    pr_apax.oid = args[0];
    pr_apax.oid_estp = args[1];
}

DECL_COMMAND(command_start_prtouch_apax, "start_prtouch_apax oid=%c cfg_regs=%c acq_tick=%u");
void
command_start_prtouch_apax(uint32_t *args)
{
    for (int i = 0; i < PRES_SEN_CNT; i++) {
        prtouch_reset_zip(&pr_apax.zip_tick[i]);
        prtouch_reset_zip(&pr_apax.zip_data[i]);
        prtouch_reset_zip(&pr_apax.zip_espd[i]);
    }
    memset(&pr_pres.buf_pres, 0, sizeof(pr_pres.buf_pres));
    pr_apax.dly_apax.last_tick = timer_read_time();
    pr_apax.cfg_regs = args[1];
    pr_apax.acq_tick = args[2];
    sendf("ack_prtouch oid=%c err=%c expar0=%u expar1=%u", pr_apax.oid, 0, 0, pr_apax.acq_tick);
}

DECL_COMMAND(command_stop_prtouch_apax, "stop_prtouch_apax oid=%c");
void
command_stop_prtouch_apax(uint32_t *args)
{
    pr_apax.acq_tick = 0;
    sendf("ack_prtouch oid=%c err=%c expar0=%u expar1=%u", pr_apax.oid, 0, 0, 0);
}

void
prtouch_apax_task(void)
{
    if (!pr_apax.acq_tick)
        return;
    if (pr_pres.use_adcx && !prtouch_ck_delay(&pr_apax.dly_apax, pr_apax.acq_tick))
        return;
    for (uint32_t i = 0, data = 0, tick = 0; i < pr_pres.sen_cont; i++) {
        tick = timer_read_time();
        if (!pr_pres.use_adcx && pr_pres.buf_pres.reg_vals[i] != pr_apax.cfg_regs
            && pr_pres.buf_pres.sta_regs[i] % 2 == 0) {
            data = pres_csx_w_cfg(i, pr_apax.cfg_regs);
            pr_pres.buf_pres.sta_regs[i] += data != 0;
        } else if (!pr_pres.use_adcx && pr_pres.buf_pres.reg_vals[i] != pr_apax.cfg_regs
                   && pr_pres.buf_pres.sta_regs[i] % 2 == 1) {
            data = pres_csx_r_cfg(i, &pr_pres.buf_pres.reg_vals[i]);
            pr_pres.buf_pres.sta_regs[i] += data != 0;
        } else {
            data = pres_get_datas(i);
        }
        if (data == 0x80000000)
            continue;
        extern int32_t step_prtouch_get_ivt(int32_t);
        int32_t cnt_tick = prtouch_write_zip(&pr_apax.zip_tick[i], tick);
        int32_t cnt_data = prtouch_write_zip(&pr_apax.zip_data[i], data);
        int32_t cnt_espd = prtouch_write_zip(&pr_apax.zip_espd[i], step_prtouch_get_ivt(pr_apax.oid_estp));

        if (cnt_tick + cnt_data + cnt_espd < KLIPPY_ZIP_SIZE)
            continue;
        // Stock sends the pres part's oid here, not pr_apax.oid (notes/issues/mcu_firmware.md).
        sendf("resault_prtouch_apax oid=%c ch=%c len=%c ticks=%.*s datas=%.*s espds=%.*s", pr_pres.oid, i,
              pr_apax.zip_tick[i].idx_tile, cnt_tick, prtouch_read_zip(&pr_apax.zip_tick[i]),
              cnt_data, prtouch_read_zip(&pr_apax.zip_data[i]),
              cnt_espd, prtouch_read_zip(&pr_apax.zip_espd[i]));
    }
}

void
prtouch_task(void)
{
    prtouch_pres_task();
    prtouch_step_task();
    prtouch_apax_task();
}
