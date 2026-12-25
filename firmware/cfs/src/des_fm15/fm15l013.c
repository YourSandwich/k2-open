/* CFS main board reference: the FM15L013 secure-element driver of cfs0_153 (0x080143b0-0x08015db3). A bit-banged I2C
 * bus (SCL, SDA in fm15_pins) carries checksummed frames; on them run APDUs, most 3DES-encrypted under a session key,
 * that detect, authenticate and read the RFID tags and keep their life counters. GPLv3. */
#include "des_fm15.h"

#define FM15_ADDR_WRITE 0xE2
#define FM15_ADDR_READ 0xE3
#define FM15_FRAME_APDU 2
#define FM15_FRAME_POWER_ON 0x30

/* RT-Thread's LOG_W and LOG_I (include/rtdbg.h:104-107, 142-148) with colour on and DBG_TAG "rfid" */
#define FM15_LOG(header, ...)                                                                                          \
    do {                                                                                                               \
        rt_kprintf(header);                                                                                            \
        rt_kprintf(__VA_ARGS__);                                                                                       \
        rt_kprintf("\033[0m\n");                                                                                       \
    } while (0)
#define LOG_W(...) FM15_LOG("\033[33m[W/rfid] ", __VA_ARGS__)
#define LOG_I(...) FM15_LOG("\033[32m[I/rfid] ", __VA_ARGS__)

static inline uint16_t sw_at(const uint8_t *reply, uint16_t len)
{
    return (uint16_t)(reply[len - 2] << 8 | reply[len - 1]);
}

void fm15_dump(uint16_t n, const uint8_t *buf)
{
    uint16_t i;

    for (i = 0; i < n; i++) {
        rt_kprintf("%02x ", buf[i]);
        if ((i & 7) == 7)
            rt_kprintf("\n");
    }
    rt_kprintf("\n");
}

int fm15_get_key(uint8_t key[16])
{
    rfid_key_read(key);
    return 16;
}

/* The 8-byte ID from the 96-bit unique ID at 0x1FFFF7E8: word 0, then word 1 AND word 2. */
int fm15_get_chip_id(uint32_t id[2])
{
    const volatile uint32_t *uid = (const volatile uint32_t *)0x1FFFF7E8;
    uint32_t w1 = uid[1], w2 = uid[2];

    id[0] = uid[0];
    id[1] = w1 & w2;
    return 8;
}

void fm15_i2c_stop(void)
{
    rt_pin_write(fm15_pins[1], 0);
    rt_pin_write(fm15_pins[0], 1);
    rt_hw_us_delay(5);
    rt_pin_write(fm15_pins[1], 1);
    rt_hw_us_delay(5);
}

void fm15_i2c_start(void)
{
    rt_pin_write(fm15_pins[1], 1);
    rt_pin_write(fm15_pins[0], 1);
    rt_hw_us_delay(5);
    rt_pin_write(fm15_pins[1], 0);
    rt_hw_us_delay(5);
}

void fm15_sda_out(void)
{
    rt_pin_mode(fm15_pins[1], PIN_MODE_OUTPUT);
}

void fm15_sda_in(void)
{
    rt_pin_mode(fm15_pins[1], PIN_MODE_INPUT);
}

int fm15_init(void)
{
    uint32_t id[2];

    rcu_periph_clock_enable(0x603);
    rcu_periph_clock_enable(0x604);
    rcu_periph_clock_enable(0x605);
    rt_pin_mode(fm15_pins[0], PIN_MODE_OUTPUT);
    rt_pin_mode(fm15_pins[1], PIN_MODE_OUTPUT);
    rt_pin_write(fm15_pins[0], 1);
    rt_pin_write(fm15_pins[1], 1);
    fm15_get_chip_id(id);
    rt_kprintf("mcu uid = ");
    fm15_dump(8, (const uint8_t *)id);
    rt_kprintf("device init\n");
    if (fm15_inited == 0) {
        fm15_inited = 1;
        rt_mutex_init(&fm15_i2c_lock, "i2c", RT_IPC_FLAG_PRIO);
    }
    return 0;
}

/* Clocks out byte, MSB first, then polls SDA for the ACK up to 501 times 1 us apart; *ack is 0 or FM15_ERR_NACK. */
void fm15_i2c_write(uint8_t byte, uint8_t *ack)
{
    rt_int8_t level;
    int i;

    fm15_sda_out();
    rt_pin_write(fm15_pins[0], 0);
    for (i = 0; i < 8; i++) {
        rt_pin_write(fm15_pins[0], 0);
        rt_hw_us_delay(5);
        rt_pin_write(fm15_pins[1], byte >> 7);
        byte = (uint8_t)(byte << 1);
        rt_pin_write(fm15_pins[0], 1);
        rt_hw_us_delay(5);
    }
    rt_pin_write(fm15_pins[0], 0);
    fm15_sda_in();
    rt_hw_us_delay(5);
    rt_pin_write(fm15_pins[0], 1);
    for (i = 500;; i--) {
        level = rt_pin_read(fm15_pins[1]);
        *ack = (uint8_t)level;
        if (level == 0)
            break;
        rt_hw_us_delay(1);
        if (i == 0)
            break;
    }
    rt_hw_us_delay(5);
    rt_pin_write(fm15_pins[0], 0);
    fm15_sda_out();
    rt_hw_us_delay(5);
    if (*ack != 0)
        *ack = FM15_ERR_NACK;
}

void fm15_i2c_read_ack(uint8_t *byte)
{
    uint8_t value = 0;
    int i;

    rt_pin_write(fm15_pins[0], 0);
    fm15_sda_in();
    for (i = 0; i < 8; i++) {
        rt_pin_write(fm15_pins[0], 0);
        rt_hw_us_delay(5);
        rt_pin_write(fm15_pins[0], 1);
        value = (uint8_t)((uint8_t)rt_pin_read(fm15_pins[1]) | value << 1);
        rt_hw_us_delay(5);
    }
    *byte = value;
    rt_pin_write(fm15_pins[0], 0);
    fm15_sda_out();
    rt_pin_write(fm15_pins[1], 0);
    rt_hw_us_delay(5);
    rt_pin_write(fm15_pins[0], 1);
    rt_hw_us_delay(5);
    rt_pin_write(fm15_pins[0], 0);
    rt_hw_us_delay(5);
}

/* Triple DES ECB, then the data up to the last 0x80; without one, *outlen is 255 (stock's count from 0 down). */
void fm15_decrypt_unpad(const uint8_t *in, uint32_t len, const uint8_t *key, int keylen, uint8_t *out,
                        uint16_t *outlen)
{
    /* stock size: a reply without 0x80 copies 255 bytes past it (stock defect, kept) */
    uint8_t dec[36];
    uint32_t n = len;
    int was_zero;

    (void)keylen;
    if (len == 0) {
        *outlen = 0;
        return;
    }
    des3_ecb_decrypt(dec, in, len, key, 16);
    do {
        was_zero = n == 0;
        n = (n - 1) & 0xFF;
    } while (!was_zero && dec[n] != 0x80);
    fm15_memmove(out, dec, (int)n);
    *outlen = (uint16_t)n;
}

/* The last byte of a read: like fm15_i2c_read_ack, but its ninth clock drives SCL where the ACK one drives SDA. */
uint8_t fm15_i2c_read_nack(void)
{
    uint8_t value = 0;
    uint8_t i;

    rt_pin_write(fm15_pins[0], 0);
    fm15_sda_in();
    for (i = 0; i < 8; i++) {
        rt_pin_write(fm15_pins[0], 0);
        rt_hw_us_delay(5);
        rt_pin_write(fm15_pins[0], 1);
        value = (uint8_t)((uint8_t)rt_pin_read(fm15_pins[1]) | value << 1);
        rt_hw_us_delay(5);
    }
    rt_pin_write(fm15_pins[0], 0);
    fm15_sda_out();
    rt_pin_write(fm15_pins[0], 1);
    rt_hw_us_delay(5);
    rt_pin_write(fm15_pins[0], 1);
    rt_hw_us_delay(5);
    rt_pin_write(fm15_pins[0], 0);
    rt_hw_us_delay(5);
    return value;
}

/* Inits the bus and addresses the chip, three tries 10 ms apart; returns 0 or FM15_ERR_NACK. */
uint8_t rfid_fm15l013_check(void)
{
    uint8_t ack, retry;

    fm15_init();
    for (retry = 0; retry < 3; retry++) {
        fm15_i2c_start();
        fm15_i2c_write(FM15_ADDR_WRITE, &ack);
        fm15_i2c_stop();
        if (ack == 0)
            break;
        rt_thread_mdelay(10);
        rt_kprintf("retry %d\n", retry);
    }
    rt_kprintf("%s ret=%d\n", "rfid_fm15l013_check", ack);
    return ack;
}

/* One frame: length + 3 (two bytes, low first), 0, type, the data, then the XOR of all of them. A NACK ends the
 * frame without a stop. Returns 0 or FM15_ERR_NACK. */
uint8_t fm15_send(uint8_t type, const uint8_t *data, uint16_t len)
{
    uint8_t head[4], sum, ack;
    uint16_t i;

    head[0] = (uint8_t)(len + 3);
    head[1] = (uint8_t)((len + 3) >> 8);
    head[2] = 0;
    head[3] = type;
    rt_mutex_take(&fm15_i2c_lock, RT_WAITING_FOREVER);
    fm15_i2c_start();
    fm15_i2c_write(FM15_ADDR_WRITE, &ack);
    for (i = 0; ack == 0 && i < 4; i++)
        fm15_i2c_write(head[i], &ack);
    sum = (uint8_t)(head[0] ^ head[1] ^ head[2] ^ head[3]);
    for (i = 0; ack == 0 && i < len; i++) {
        fm15_i2c_write(data[i], &ack);
        sum ^= data[i];
    }
    if (ack == 0) {
        fm15_i2c_write(sum, &ack);
        fm15_i2c_stop();
    }
    rt_mutex_release(&fm15_i2c_lock);
    rt_thread_mdelay(5);
    return ack;
}

/* One reply frame into data (at most 29 bytes); returns its status byte, FM15_ERR_NACK, FM15_ERR_LEN (no stop) or
 * FM15_ERR_SUM. */
uint8_t fm15_recv(uint8_t *data, uint16_t *len)
{
    uint8_t head[4], sum, ack;
    uint32_t n;
    uint16_t i;

    *len = 0;
    rt_mutex_take(&fm15_i2c_lock, RT_WAITING_FOREVER);
    fm15_i2c_start();
    fm15_i2c_write(FM15_ADDR_READ, &ack);
    if (ack != 0) {
        fm15_i2c_stop();
        rt_mutex_release(&fm15_i2c_lock);
        return ack;
    }
    fm15_i2c_read_ack(&head[0]);
    fm15_i2c_read_ack(&head[1]);
    n = head[0] + head[1] * 256u - 3;
    if (n >= 30) {
        *len = 0;
        rt_mutex_release(&fm15_i2c_lock);
        return FM15_ERR_LEN;
    }
    fm15_i2c_read_ack(&head[2]);
    fm15_i2c_read_ack(&head[3]);
    *len = (uint16_t)n;
    sum = (uint8_t)(head[0] ^ head[1] ^ head[2] ^ head[3]);
    for (i = 0; i < *len; i++) {
        fm15_i2c_read_ack(&data[i]);
        sum ^= data[i];
    }
    ack = fm15_i2c_read_nack();
    fm15_i2c_stop();
    rt_mutex_release(&fm15_i2c_lock);
    if (ack != sum) {
        *len = 0;
        return FM15_ERR_SUM;
    }
    rt_thread_mdelay(5);
    return head[3];
}

/* Records the probe's result in the app's two chip-state bytes. */
void fm15_detect(void)
{
    uint8_t ret = rfid_fm15l013_check();
    uint8_t i;

    for (i = 0; i < 2; i++)
        g_init_flags.rfid[i] = ret;
}

/* Sends one APDU frame and polls for its reply: a busy status retries at once, a NACK after wait_ms + 1 ms, and
 * every NACK also takes wait_ms from budget. */
int fm15_transceive(const uint8_t *tx, uint16_t txlen, uint8_t *rx, uint16_t *rxlen, int wait_ms, uint32_t budget)
{
    uint32_t spent;
    int ret;

    *rxlen = 0;
    ret = fm15_send(FM15_FRAME_APDU, tx, txlen);
    if (ret != 0)
        return ret;
    for (spent = 0; spent < budget; spent++) {
        ret = fm15_recv(rx, rxlen);
        if (ret == FM15_ERR_NACK) {
            rt_thread_mdelay(wait_ms);
            spent += (uint32_t)wait_ms;
            rt_thread_mdelay(1);
        } else if (ret != FM15_BUSY) {
            return ret;
        }
    }
    return ret;
}

#include "fm15_tag.c"

/* INS 0x77 on reader: the tag's ATQA, UID and SAK into info (4-byte UIDs when ATQA 04 00 and SAK 8). */
uint16_t fm15_tag_detect(uint16_t p1p2, uint8_t reader, struct fm15_tag_info *info)
{
    uint8_t i, uid_len;
    uint16_t sw;

    apdu_head(0x80, 0x77, p1p2, 1);
    fm15_tx[5] = reader;
    sw = secure_xfer(100);
    if (sw != SW_OK)
        return sw;
    fm15_decrypt_unpad(fm15_rx, (uint8_t)fm15_rx_len - 2, fm15_key, 16, fm15_plain, &fm15_plain_len);
    if (info == NULL)
        return sw;
    uid_len = fm15_plain[0] == 4 && fm15_plain[1] == 0 && fm15_plain[6] == 8 ? 4 : 7;
    fm15_dump(uid_len, fm15_plain + 2);
    info->atqa[0] = fm15_plain[0];
    info->atqa[1] = fm15_plain[1];
    for (i = 0; i < uid_len; i++)
        info->uid[i] = fm15_plain[2 + i];
    info->sak = fm15_plain[2 + uid_len];
    info->uid_len = uid_len;
    return sw;
}

/* INS 0x75 with one data byte; nothing calls it. */
uint16_t fm15_ins75_byte(uint32_t unused, uint16_t p1p2, uint8_t value)
{
    uint16_t sw;

    (void)unused;
    apdu_head(0x80, 0x75, p1p2, 1);
    fm15_tx[5] = value;
    sw = secure_xfer(2000);
    if (sw == SW_OK)
        fm15_decrypt_unpad(fm15_rx, (uint8_t)fm15_rx_len - 2, fm15_key, 16, fm15_plain, &fm15_plain_len);
    return sw;
}

/* INS 0x75 on the tag uid at reader; P2 must have bit 7 set, else 0xFFE8. */
uint16_t fm15_tag_auth(uint16_t p1p2, uint8_t reader, uint8_t *out, uint16_t *outlen, const uint8_t uid[7])
{
    uint16_t sw;

    if ((p1p2 & 0x80) == 0)
        return 0xFFE8;
    apdu_head(0x80, 0x75, p1p2, 8);
    fm15_memmove(fm15_tx + 5, uid, 7);
    fm15_tx[12] = reader;
    sw = secure_xfer(2000);
    if (sw == SW_OK)
        fm15_decrypt_unpad(fm15_rx, (uint8_t)fm15_rx_len - 2, fm15_key, 16, out, outlen);
    return sw;
}

/* INS 0x7F with data, the tag uid and, when not 0, extra; P2 bit 7 set and P1 not 0, else 0xFFE8. Nothing calls
 * it. */
uint16_t fm15_tag_write_ext(uint32_t p1p2, uint8_t len, const uint8_t *data, uint32_t unused1, uint32_t unused2,
                            const uint8_t uid[7], uint8_t extra)
{
    int ret;

    (void)unused1;
    (void)unused2;
    if ((p1p2 & 0x80) == 0 || p1p2 >> 8 == 0)
        return 0xFFE8;
    apdu_head(0x80, 0x7F, (uint16_t)p1p2, len);
    if (extra == 0) {
        fm15_tx[4] = (uint8_t)(len + 7);
    } else {
        fm15_tx[4] = (uint8_t)(len + 8);
        fm15_tx[len + 12] = extra;
    }
    fm15_memmove(fm15_tx + 5, data, len);
    fm15_memmove(fm15_tx + len + 5, uid, 7);
    fm15_encrypt_pad(fm15_tx + 5, fm15_tx[4], fm15_key, 16, fm15_tx + 5, &fm15_tx[4]);
    ret = fm15_transceive(fm15_tx, (uint16_t)(fm15_tx[4] + 5), fm15_rx, &fm15_rx_len, 1, 2000);
    return ret == 0 ? sw_at(fm15_rx, fm15_rx_len) : fm15_err_sw(ret);
}

/* INS 0x85 with a 6-byte key and the reader; nothing calls it. */
uint16_t fm15_ins85_short(uint16_t p1p2, uint8_t *out, uint16_t *outlen, uint8_t reader, const uint8_t key[6])
{
    uint16_t sw;

    apdu_head(0x80, 0x85, p1p2, 7);
    fm15_tx[11] = reader;
    fm15_memmove(fm15_tx + 5, key, 6);
    sw = secure_xfer(2000);
    if (sw == SW_OK)
        fm15_decrypt_unpad(fm15_rx, (uint8_t)fm15_rx_len - 2, fm15_key, 16, out, outlen);
    return sw;
}

/* INS 0x71 in plain, Lc 16 whatever len is: the host's challenge. */
uint16_t fm15_auth_challenge(int len, const uint8_t *data, uint8_t *rx, uint16_t *rxlen)
{
    int ret;

    apdu_head(0x80, 0x71, 0x0000, 16);
    fm15_memmove(fm15_tx + 5, data, len);
    ret = fm15_transceive(fm15_tx, (uint16_t)(len + 5), rx, rxlen, 1, 2000);
    return ret == 0 ? sw_at(rx, *rxlen) : fm15_err_sw(ret);
}

/* CLA 0x84 INS 0x73 P1 1 in plain, Lc 8: the host's response. */
uint16_t fm15_auth_response(int len, const uint8_t *data, uint8_t *rx, uint16_t *rxlen)
{
    int ret;

    apdu_head(0x84, 0x73, 0x0100, 8);
    fm15_memmove(fm15_tx + 5, data, len);
    ret = fm15_transceive(fm15_tx, (uint16_t)(len + 5), rx, rxlen, 1, 2000);
    return ret == 0 ? sw_at(rx, *rxlen) : fm15_err_sw(ret);
}

/* Mutual authentication under the app's RFID key: challenge = chip ID + 8 random bytes; the chip answers 16 bytes,
 * whose first 8 must decrypt to the random half. The session key is the triple DES of the answer's first 8 bytes
 * and the encrypted second 8; *keylen 16 on success, 0xFFCE when the chip's half does not match. */
int fm15_session_open(uint8_t key[16], uint16_t *keylen)
{
    uint32_t challenge[4];
    uint8_t *chal = (uint8_t *)challenge;
    uint8_t resp[36], app_key[16], sess[16];
    uint16_t resp_len;
    uint32_t seed;
    uint8_t i;
    int sw;

    *keylen = 0;
    srand(fm15_seed);
    seed = fm15_seed;
    fm15_seed = seed + 1;
    if (seed > 0x7FFFFFFF)
        fm15_seed = 0;
    for (i = 0; i < 16; i++)
        chal[i] = (uint8_t)rand();
    fm15_get_chip_id(challenge);
    sw = fm15_auth_challenge(16, chal, resp, &resp_len);
    if (sw != SW_OK)
        return sw;
    rfid_key_read(app_key);
    des3_ecb_decrypt(key, resp, 8, app_key, 16);
    if (memcmp(key, chal + 8, 8) != 0)
        return 0xFFCE;
    fm15_memmove(sess, resp, 8);
    des3_ecb_encrypt(sess + 8, resp + 8, 8, app_key, 16);
    sw = fm15_auth_response(8, sess + 8, resp, &resp_len);
    if (sw == SW_OK) {
        des3_ecb_encrypt(key, sess, 16, app_key, 16);
        *keylen = 16;
    }
    return sw;
}

/* Authenticates the tag, reads its life count and, when not zero, decrements it and wants zero back. 0, or the
 * step that failed: 0x11-0x13, 0x22-0x24. Nothing calls it. */
int fm15_life_check(struct fm15_tag *tag)
{
    uint8_t count[4], back[4];
    uint16_t count_len, back_len;

    if (fm15_tag_auth(0xFF81, (uint8_t)tag->reader, back, &back_len, tag->info.uid) != SW_OK)
        return 0x11;
    if (fm15_life_get(count, &count_len) != SW_OK)
        return 0x12;
    if (count_len != 4)
        return 0x13;
    if (count[0] == 0 && count[1] == 0 && count[2] == 0 && count[3] == 0)
        return 0;
    if (fm15_life_dec(4, count, back, &back_len) != SW_OK)
        return 0x22;
    if (back_len != 4)
        return 0x23;
    if (back[0] != 0 || back[1] != 0 || back[2] != 0 || back[3] != 0)
        return 0x24;
    return 0;
}

/* Wakes the chip (frame 0x30, up to 2000 polls 1 ms apart), checks its applet, opens a session and installs its key,
 * then sets reader registers 0x28 and 0x29 from fm15_reader_cfg. 0; 2, 0xFB or 3 for the steps; else the bus's. */
int fm15_power_on(void)
{
    uint8_t buf[32];
    uint16_t len;
    uint32_t poll, polls;
    int ret;

    ret = fm15_send(FM15_FRAME_POWER_ON, NULL, 0);
    polls = ret == 0 ? 2000 : 0;
    for (poll = 0; poll < polls; poll++) {
        ret = fm15_recv(fm15_plain, &fm15_plain_len);
        if (ret != 0) {
            rt_thread_mdelay(1);
            continue;
        }
        ret = fm15_chip_version(buf, &len);
        if (ret != SW_OK) {
            LOG_W("get_chip_ver_sw failed sw=%x!\n", ret);
            return 2;
        }
        if (fm15_session_open(fm15_plain, &fm15_plain_len) != SW_OK)
            return 0xFB;
        if (fm15_plain_len != 16)
            return 3;
        __aeabi_memcpy(fm15_key, fm15_plain, 16);
        ret = fm15_reader_set(0, 0, 15, fm15_reader_cfg, 0x28, 0, buf, &len);
        if (ret != SW_OK)
            LOG_W("set_tag_reader 0x%x error ret = %x\n", 0x28, ret);
        ret = fm15_reader_set(0, 0, 15, fm15_reader_cfg, 0x29, 0, buf, &len);
        if (ret != SW_OK)
            LOG_W("set_tag_reader 0x%x error ret = %x\n", 0x29, ret);
        return 0;
    }
    LOG_W("rfid_mcu_power_on failed %d!\n", ret);
    return ret;
}

/* On 0x6985 or 0x6A88 the session is gone: clear both flags, probe again and power the chip on anew. */
void rfid_auth_check(int sw)
{
    if (sw != 0x6985 && sw != 0x6A88)
        return;
    LOG_W("%s sw=%x error!!", "rfid_auth_check", sw);
    fm15_session_ok = 0;
    rfid_key_cached = 0;
    fm15_detect();
    if (fm15_power_on() == 0)
        fm15_session_ok = 1;
}

/* Reads the detected tag into tag: a 4-byte MIFARE tag (ATQA 04 00, SAK 8) as blocks 4-6 under a key derived from
 * its UID; any other as pages 0-4 (hex into tag->data) and its total, remaining, used and life values. */
int fm15_tag_read(struct fm15_tag *tag)
{
    uint8_t reader = (uint8_t)tag->reader;
    uint8_t buf[40], key[6], block[16];
    uint16_t len;
    uint16_t sw;
    uint8_t i;

    if (tag->info.atqa[0] == 4 && tag->info.atqa[1] == 0 && tag->info.sak == 8) {
        rfid_derive_key(tag->info.uid, key);
        sw = fm15_tag_read_block(0xFF84, buf, &len, reader, key, tag->info.uid);
        if (sw != SW_OK) {
            rfid_auth_check(sw);
            return 1;
        }
        rfid_block_decrypt(buf, block);
        __aeabi_memcpy(tag->data, block, 16);
        sw = fm15_tag_read_block(0xFF85, buf, &len, reader, key, tag->info.uid);
        if (sw != SW_OK) {
            rfid_auth_check(sw);
            return 2;
        }
        rfid_block_decrypt(buf, block);
        __aeabi_memcpy(tag->data + 16, block, 16);
        sw = fm15_tag_read_block(0xFF86, buf, &len, reader, key, tag->info.uid);
        if (sw != SW_OK) {
            rfid_auth_check(sw);
            return 3;
        }
        rfid_block_decrypt(buf, block);
        for (i = 0; i < 8; i++)
            tag->data[32 + i] = block[i];
        return 0;
    }
    for (i = 0; i < 5; i++) {
        sw = fm15_tag_read_page((uint16_t)(0xFF80 | i), buf + 4 * i, &len, tag->info.uid, reader);
        if (sw != SW_OK) {
            rfid_auth_check(sw);
            return 0x10;
        }
    }
    for (i = 0; i < 20; i++) {
        tag->data[2 * i] = (uint8_t)((buf[i] >> 4) + ((buf[i] >> 4) < 10 ? '0' : '7'));
        tag->data[2 * i + 1] = (uint8_t)((buf[i] & 0xF) + ((buf[i] & 0xF) < 10 ? '0' : '7'));
    }
    sw = fm15_tag_auth(0xFF81, reader, buf, &len, tag->info.uid);
    if (sw != SW_OK) {
        rfid_auth_check(sw);
        return 6;
    }
    if (fm15_tag_read_value(0x10, buf, &len) != SW_OK)
        return 3;
    fm15_dump(4, buf);
    tag->total = bcd8(buf) * 1000;
    if (fm15_tag_read_value(0x11, buf, &len) != SW_OK)
        return 3;
    tag->unused_pct = bcd8(buf);
    if (fm15_tag_read_value(0x12, buf, &len) != SW_OK)
        return 3;
    fm15_dump(4, buf);
    tag->used = bcd8(buf);
    if (fm15_life_get(buf, &len) != SW_OK)
        return 3;
    fm15_dump(4, buf);
    tag->life = (uint32_t)buf[0] << 24 | (uint32_t)buf[1] << 16 | (uint32_t)buf[2] << 8 | buf[3];
    return 0;
}

/* Authenticates the tag and reads its life count: 1 when it is zero, 0 when not, 0x11-0x13 a failed step. Nothing
 * calls it. */
int fm15_life_empty(struct fm15_tag *tag)
{
    uint8_t count[4];
    uint16_t count_len;
    uint16_t sw;

    if (fm15_tag_auth(0xFF81, (uint8_t)tag->reader, count, &count_len, tag->info.uid) != SW_OK)
        return 0x11;
    sw = fm15_life_get(count, &count_len);
    rt_kprintf("www:get_tag_life_count:0x%x\n", sw);
    if (sw != SW_OK)
        return 0x12;
    if (count_len != 4)
        return 0x13;
    if (count[0] != 0 || count[1] != 0 || count[2] != 0 || count[3] != 0)
        return 0;
    return 1;
}
