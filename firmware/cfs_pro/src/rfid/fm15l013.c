/* CFS Pro main board: the driver of the FM15L013 secure element, which reads and writes the filament tags,
 * 0x0800fbd4-0x080112f3 of cfs6_236. Its I2C bus is made of pins 22 (SCL) and 23 (SDA). GPLv3. */
#include "tag.h"
#include "stock_keys.h"
#include <rthw.h>

#define SCL 22
#define SDA 23
#define ADDR_WRITE 0xE2
#define ADDR_READ 0xE3
#define FRAME_APDU 0x02
#define FRAME_POWER_ON 0x30

enum { FM15_BUSY = 4, FM15_NACK = 12, FM15_BAD_LEN = 13, FM15_BAD_SUM = 14 };

#define SW_OK 0x9000
#define SW_NO_TAG 0x9EF5
#define SW_SHORT 0xFFE1
#define SW_BAD_PAGE 0xFFE8
#define SW_BAD_ANSWER 0xFFCE

struct chip_id {
    uint8_t byte[8];
};

static const uint8_t fm15_default_key[16] = FM15_DEFAULT_KEY;
static const struct chip_id rfid_default_chip_id = {FM15_DEFAULT_CHIP_ID};
static uint8_t fm15_reader_cfg[15] = FM15_READER_CFG;

uint16_t fm15_plain_len;
uint8_t fm15_key[16];
uint8_t fm15_plain[64];
/* gcc places these by name, so their names keep stock's order. */
static uint8_t fm15_rx[64];
static uint16_t fm15_rx_len;
static int fm15_seed;
static struct fm15_tag fm15_tag;
static struct fm15_tag *fm15_tag_at;
static uint8_t fm15_tx[261];
static struct rt_mutex i2c_lock;
static uint8_t inited;
static uint8_t session_ok;

uint16_t fm15_err_sw(uint8_t err)
{
    switch (err) {
    case 1:
        return 0xFFE6;
    case 2:
        return 0xFFE7;
    case 11:
        return 0xFFE1;
    case FM15_NACK:
        return 0xFFE2;
    case FM15_BAD_LEN:
        return 0xFFE3;
    case FM15_BAD_SUM:
        return 0xFFE4;
    default:
        return 0xFFE5;
    }
}

/* The last eight decimal digits, two in a byte, the highest first. */
void fm15_to_bcd(uint8_t *out, uint32_t value)
{
    uint8_t digit[8] = {0};
    int i;

    for (i = 0; i < 8; i++) {
        digit[i] = value % 10;
        value /= 10;
    }
    out[0] = digit[7] * 16 + digit[6];
    out[1] = digit[5] * 16 + digit[4];
    out[2] = digit[3] * 16 + digit[2];
    out[3] = digit[1] * 16 + digit[0];
}

/* Lets the clock go up; the chip may hold it down for 501 us. */
int fm15_scl_wait(void)
{
    int i;

    rt_pin_write(SCL, 1);
    for (i = 0; i < 501; i++) {
        if (rt_pin_read(SCL))
            return 0;
        rt_hw_us_delay(1);
    }
    return FM15_NACK;
}

void fm15_i2c_start(void)
{
    rt_pin_write(SDA, 1);
    fm15_scl_wait();
    rt_hw_us_delay(5);
    rt_pin_write(SDA, 0);
    rt_hw_us_delay(5);
}

void fm15_i2c_stop(void)
{
    rt_pin_write(SDA, 0);
    fm15_scl_wait();
    rt_hw_us_delay(5);
    rt_pin_write(SDA, 1);
    rt_hw_us_delay(5);
}

void fm15_i2c_read_ack(uint8_t *byte)
{
    uint8_t value = 0;
    int i;

    rt_pin_write(SCL, 0);
    rt_pin_write(SDA, 1);
    for (i = 0; i < 8; i++) {
        rt_pin_write(SCL, 0);
        rt_hw_us_delay(5);
        if (fm15_scl_wait())
            break;
        value <<= 1;
        value |= rt_pin_read(SDA);
        rt_hw_us_delay(5);
    }
    *byte = value;
    rt_pin_write(SCL, 0);
    rt_pin_write(SDA, 0);
    rt_hw_us_delay(5);
    fm15_scl_wait();
    rt_hw_us_delay(5);
    rt_pin_write(SCL, 0);
    rt_hw_us_delay(5);
}

static uint8_t fm15_i2c_read_nack(void)
{
    uint8_t value = 0;
    uint8_t i;

    rt_pin_write(SCL, 0);
    rt_pin_write(SDA, 1);
    for (i = 0; i < 8; i++) {
        rt_pin_write(SCL, 0);
        rt_hw_us_delay(5);
        if (fm15_scl_wait())
            break;
        value <<= 1;
        value |= rt_pin_read(SDA);
        rt_hw_us_delay(5);
    }
    rt_pin_write(SCL, 0);
    rt_pin_write(SDA, 1);
    rt_hw_us_delay(5);
    fm15_scl_wait();
    rt_hw_us_delay(5);
    rt_pin_write(SCL, 0);
    rt_hw_us_delay(5);
    return value;
}

void *fm15_memmove(void *dst, const void *src, unsigned int n)
{
    uint8_t *d = dst;
    const uint8_t *s = src;

    if (dst == NULL)
        return NULL;
    if (src == NULL)
        return NULL;
    if (n == 0)
        return NULL;
    if (d <= s || d >= s + n) {
        while (n--)
            *d++ = *s++;
    } else {
        d = d + n - 1;
        s = s + n - 1;
        while (n--)
            *d-- = *s--;
    }
    return dst;
}

static void fm15_decrypt_unpad(const uint8_t *in, uint8_t len, const uint8_t *key, int keylen, uint8_t *out,
                               uint16_t *outlen)
{
    uint8_t dec[32];
    uint8_t n;

    if (len == 0 || len > 32) {
        *outlen = 0;
        return;
    }
    des3_ecb_decrypt(dec, in, len, key, keylen);
    n = len;
    while (n--) {
        if (dec[n] == 0x80)
            break;
    }
    fm15_memmove(out, dec, n);
    *outlen = n;
}

/* Pads the data of the APDU with 0x80 and zeros to whole blocks and encrypts it. */
static void fm15_encrypt_pad(const uint8_t *in, uint8_t len, const uint8_t *key, int keylen, uint8_t *out,
                             uint8_t *outlen)
{
    uint8_t pad[8] = {0x80, 0, 0, 0, 0, 0, 0, 0};
    uint8_t enc[32];
    uint8_t n = 8 - len % 8;

    fm15_memmove(out, in, len);
    fm15_memmove(out + len, pad, n);
    *outlen = len + n;
    des3_ecb_encrypt(enc, out, *outlen, key, keylen);
    fm15_memmove(out, enc, *outlen);
}

void fm15_i2c_write(uint8_t byte, int8_t *ack)
{
    int i;

    rt_pin_write(SCL, 0);
    rt_pin_write(SCL, 0);
    for (i = 0; i < 8; i++) {
        rt_pin_write(SCL, 0);
        rt_pin_write(SCL, 0);
        rt_hw_us_delay(5);
        if (byte & 0x80)
            rt_pin_write(SDA, 1);
        else
            rt_pin_write(SDA, 0);
        byte <<= 1;
        if (fm15_scl_wait()) {
            *ack = FM15_NACK;
            return;
        }
        rt_hw_us_delay(5);
    }
    rt_pin_write(SCL, 0);
    rt_pin_write(SDA, 1);
    rt_hw_us_delay(5);
    if (fm15_scl_wait()) {
        *ack = FM15_NACK;
        return;
    }
    for (i = 0; i < 501; i++) {
        *ack = rt_pin_read(SDA);
        if (*ack == 0)
            break;
        rt_hw_us_delay(1);
    }
    rt_hw_us_delay(5);
    rt_pin_write(SCL, 0);
    rt_hw_us_delay(5);
    if (*ack)
        *ack = FM15_NACK;
}

uint8_t fm15_send(uint8_t type, const uint8_t *data, uint16_t len)
{
    uint8_t head[4];
    uint8_t sum;
    int8_t ack;
    int i;

    head[0] = len + 3;
    head[1] = (len + 3) >> 8;
    head[2] = 0;
    head[3] = type;
    rt_mutex_take(&i2c_lock, RT_WAITING_FOREVER);
    fm15_i2c_start();
    fm15_i2c_write(ADDR_WRITE, &ack);
    if (ack)
        goto out;
    for (i = 0; i < 4; i++) {
        fm15_i2c_write(head[i], &ack);
        if (ack)
            goto out;
    }
    sum = head[0] ^ head[1] ^ head[2] ^ head[3];
    for (i = 0; i < len; i++) {
        fm15_i2c_write(data[i], &ack);
        sum ^= data[i];
        if (ack)
            goto out;
    }
    fm15_i2c_write(sum, &ack);
out:
    fm15_i2c_stop();
    rt_mutex_release(&i2c_lock);
    rt_thread_mdelay(1);
    return ack;
}

/* One frame of at most 29 bytes; its status byte is the result. */
uint8_t fm15_recv(uint8_t *data, uint16_t *len)
{
    uint8_t head[4];
    uint8_t sum, got;
    int8_t ack;
    uint16_t n, i;

    *len = 0;
    rt_mutex_take(&i2c_lock, RT_WAITING_FOREVER);
    fm15_i2c_start();
    fm15_i2c_write(ADDR_READ, &ack);
    if (ack) {
        fm15_i2c_stop();
        rt_mutex_release(&i2c_lock);
        return ack;
    }
    fm15_i2c_read_ack(&head[0]);
    fm15_i2c_read_ack(&head[1]);
    n = head[0] + (head[1] << 8) - 3;
    if (n > 29) {
        *len = 0;
        fm15_i2c_stop();
        rt_mutex_release(&i2c_lock);
        return FM15_BAD_LEN;
    }
    fm15_i2c_read_ack(&head[2]);
    fm15_i2c_read_ack(&head[3]);
    sum = head[0] ^ head[1] ^ head[2] ^ head[3];
    *len = n;
    for (i = 0; i < *len; i++) {
        fm15_i2c_read_ack(&data[i]);
        sum ^= data[i];
    }
    got = fm15_i2c_read_nack();
    fm15_i2c_stop();
    rt_mutex_release(&i2c_lock);
    if (sum != got) {
        *len = 0;
        return FM15_BAD_SUM;
    }
    rt_thread_mdelay(1);
    return head[3];
}

/* Sends an APDU and reads until the chip answers or the budget, about in milliseconds, is used up. */
static uint8_t fm15_transceive(const uint8_t *tx, uint16_t txlen, uint8_t *rx, uint16_t *rxlen, uint32_t wait,
                               uint32_t budget)
{
    uint32_t spent = 0;
    uint8_t ret;

    *rxlen = 0;
    ret = fm15_send(FRAME_APDU, tx, txlen);
    if (ret)
        return ret;
    do {
        ret = fm15_recv(rx, rxlen);
        if (ret == FM15_NACK) {
            rt_thread_mdelay(wait);
            spent += wait;
            rt_thread_mdelay(1);
        } else if (ret != FM15_BUSY) {
            break;
        }
        spent++;
    } while (spent < budget);
    return ret;
}

uint16_t fm15_tag_auth(uint16_t p1p2, uint8_t reader, uint8_t *out, uint16_t *outlen, const uint8_t *uid)
{
    uint8_t ret;
    uint16_t sw;

    fm15_tx[0] = 0x80;
    fm15_tx[1] = 0x75;
    fm15_tx[2] = p1p2 >> 8;
    fm15_tx[3] = p1p2;
    fm15_tx[4] = 8;
    fm15_memmove(&fm15_tx[5], uid, 7);
    fm15_tx[12] = reader;
    fm15_encrypt_pad(&fm15_tx[5], fm15_tx[4], fm15_key, 16, &fm15_tx[5], &fm15_tx[4]);
    ret = fm15_transceive(fm15_tx, fm15_tx[4] + 5, fm15_rx, &fm15_rx_len, 1, 2000);
    if (ret == 0) {
        if (fm15_rx_len < 2)
            return SW_SHORT;
        sw = fm15_rx[fm15_rx_len - 2] << 8 | fm15_rx[fm15_rx_len - 1];
    } else {
        sw = fm15_err_sw(ret);
    }
    if (sw == SW_OK)
        fm15_decrypt_unpad(fm15_rx, fm15_rx_len - 2, fm15_key, 16, out, outlen);
    return sw;
}

int fm15_key_valid(void)
{
    uint8_t key[16];
    uint8_t i;

    rfid_key_read(key);
    for (i = 0; i < 16; i++) {
        if (key[i] != 0x00 && key[i] != 0xFF)
            return 1;
    }
    return 0;
}

int fm15_get_key(uint8_t *key)
{
    rfid_key_read(key);
    if (!fm15_key_valid())
        memcpy(key, fm15_default_key, 16);
    return 16;
}

int fm15_get_chip_id(uint8_t *id)
{
    uint32_t uid[3];

    uid[0] = *(uint32_t *)0x1FFFF7E8;
    uid[1] = *(uint32_t *)0x1FFFF7EC;
    uid[1] &= *(uint32_t *)0x1FFFF7F0;
    memcpy(id, uid, 8);
    if (!fm15_key_valid())
        *(struct chip_id *)id = rfid_default_chip_id;
    return 8;
}

uint16_t fm15_tag_detect(uint16_t p1p2, uint8_t reader, struct fm15_tag_info *info)
{
    uint8_t ret;
    uint16_t sw;

    fm15_tx[0] = 0x80;
    fm15_tx[1] = 0x77;
    fm15_tx[2] = p1p2 >> 8;
    fm15_tx[3] = p1p2;
    fm15_tx[4] = 1;
    fm15_tx[5] = reader;
    fm15_encrypt_pad(&fm15_tx[5], fm15_tx[4], fm15_key, 16, &fm15_tx[5], &fm15_tx[4]);
    ret = fm15_transceive(fm15_tx, fm15_tx[4] + 5, fm15_rx, &fm15_rx_len, 1, 100);
    if (ret == 0) {
        if (fm15_rx_len < 2)
            return SW_SHORT;
        sw = fm15_rx[fm15_rx_len - 2] << 8 | fm15_rx[fm15_rx_len - 1];
    } else {
        sw = fm15_err_sw(ret);
    }
    if (sw == SW_OK) {
        fm15_decrypt_unpad(fm15_rx, fm15_rx_len - 2, fm15_key, 16, fm15_plain, &fm15_plain_len);
        if (info != NULL) {
            if (fm15_plain[0] == 4 && fm15_plain[1] == 0 && fm15_plain[6] == 8) {
                memcpy(info->atqa, fm15_plain, 2);
                memcpy(info->uid, &fm15_plain[2], 4);
                info->sak = fm15_plain[6];
                info->uid_len = 4;
            } else {
                memcpy(info->atqa, fm15_plain, 2);
                memcpy(info->uid, &fm15_plain[2], 7);
                info->sak = fm15_plain[9];
                info->uid_len = 7;
            }
        }
    }
    return sw;
}

uint16_t fm15_tag_write(uint16_t p1p2, uint8_t len, const uint8_t *data)
{
    uint8_t ret;

    fm15_tx[0] = 0x80;
    fm15_tx[1] = 0x7F;
    fm15_tx[2] = p1p2 >> 8;
    fm15_tx[3] = p1p2;
    fm15_tx[4] = len;
    fm15_memmove(&fm15_tx[5], data, len);
    fm15_encrypt_pad(&fm15_tx[5], fm15_tx[4], fm15_key, 16, &fm15_tx[5], &fm15_tx[4]);
    ret = fm15_transceive(fm15_tx, fm15_tx[4] + 5, fm15_plain, &fm15_plain_len, 1, 2000);
    if (ret == 0) {
        if (fm15_plain_len < 2)
            return SW_SHORT;
        return fm15_plain[fm15_plain_len - 2] << 8 | fm15_plain[fm15_plain_len - 1];
    }
    return fm15_err_sw(ret);
}

uint16_t fm15_tag_read_page(uint16_t p1p2, uint8_t *out, uint16_t *outlen, const uint8_t *uid, uint8_t reader)
{
    uint8_t ret;
    uint16_t sw;

    if (!(p1p2 & 0x80) || p1p2 >> 8 == 0)
        return SW_BAD_PAGE;
    fm15_tx[0] = 0x80;
    fm15_tx[1] = 0x79;
    fm15_tx[2] = p1p2 >> 8;
    fm15_tx[3] = p1p2;
    fm15_tx[4] = 8;
    fm15_tx[12] = reader;
    fm15_memmove(&fm15_tx[5], uid, 7);
    fm15_encrypt_pad(&fm15_tx[5], fm15_tx[4], fm15_key, 16, &fm15_tx[5], &fm15_tx[4]);
    ret = fm15_transceive(fm15_tx, fm15_tx[4] + 5, fm15_rx, &fm15_rx_len, 1, 2000);
    if (ret == 0) {
        if (fm15_rx_len < 2)
            return SW_SHORT;
        sw = fm15_rx[fm15_rx_len - 2] << 8 | fm15_rx[fm15_rx_len - 1];
    } else {
        sw = fm15_err_sw(ret);
    }
    if (sw == SW_OK)
        fm15_decrypt_unpad(fm15_rx, fm15_rx_len - 2, fm15_key, 16, out, outlen);
    return sw;
}

/* The chip's version, out of an applet that is selected for it and left again. */
uint16_t fm15_chip_version(uint8_t *out, uint16_t *outlen)
{
    uint8_t ret;
    uint16_t sw;

    fm15_tx[0] = 0x00;
    fm15_tx[1] = 0xA4;
    fm15_tx[2] = 0x04;
    fm15_tx[3] = 0x00;
    fm15_tx[4] = 12;
    memcpy(&fm15_tx[5], "Temporary.MF", 12);
    ret = fm15_transceive(fm15_tx, 17, fm15_rx, &fm15_rx_len, 1, 2000);
    if (ret == 0) {
        if (fm15_rx_len < 2)
            return SW_SHORT;
        sw = fm15_rx[fm15_rx_len - 2] << 8 | fm15_rx[fm15_rx_len - 1];
    } else {
        sw = fm15_err_sw(ret);
    }
    if (sw != SW_OK)
        return sw;
    fm15_tx[0] = 0x80;
    fm15_tx[1] = 0xCA;
    fm15_tx[2] = 0x00;
    fm15_tx[3] = 0xF1;
    fm15_tx[4] = 10;
    ret = fm15_transceive(fm15_tx, 5, fm15_rx, &fm15_rx_len, 1, 2000);
    if (ret == 0) {
        if (fm15_rx_len >= 2)
            sw = fm15_rx[fm15_rx_len - 2] << 8 | fm15_rx[fm15_rx_len - 1];
    } else {
        sw = fm15_err_sw(ret);
    }
    if (sw != SW_OK)
        return sw;
    *outlen = fm15_rx_len;
    memcpy(out, fm15_rx, *outlen - 2);
    fm15_tx[0] = 0x00;
    fm15_tx[1] = 0xA4;
    fm15_tx[2] = 0x00;
    fm15_tx[3] = 0x00;
    fm15_tx[4] = 0;
    ret = fm15_transceive(fm15_tx, 5, fm15_rx, &fm15_rx_len, 1, 2000);
    if (ret == 0) {
        if (fm15_rx_len >= 2)
            sw = fm15_rx[fm15_rx_len - 2] << 8 | fm15_rx[fm15_rx_len - 1];
    } else {
        sw = fm15_err_sw(ret);
    }
    return sw;
}

uint16_t fm15_reader_set(uint8_t p1, uint8_t p2, uint8_t len, const uint8_t *data, uint8_t reg, uint8_t value,
                                uint8_t *out, uint16_t *outlen)
{
    uint8_t padded;
    uint8_t ret;
    uint16_t sw;

    fm15_tx[0] = 0x80;
    fm15_tx[1] = 0x70;
    fm15_tx[2] = p1;
    fm15_tx[3] = p2;
    fm15_tx[4] = len + 2;
    fm15_memmove(&fm15_tx[5], data, len);
    fm15_tx[len + 5] = reg;
    padded = fm15_tx[4];
    fm15_tx[len + 6] = value;
    fm15_encrypt_pad(&fm15_tx[5], padded, fm15_key, 16, &fm15_tx[5], &fm15_tx[4]);
    ret = fm15_transceive(fm15_tx, fm15_tx[4] + 5, fm15_rx, &fm15_rx_len, 1, 2000);
    if (ret == 0) {
        if (fm15_rx_len < 2)
            return SW_SHORT;
        sw = fm15_rx[fm15_rx_len - 2] << 8 | fm15_rx[fm15_rx_len - 1];
    } else {
        sw = fm15_err_sw(ret);
    }
    if (sw == SW_OK)
        fm15_decrypt_unpad(fm15_rx, fm15_rx_len - 2, fm15_key, 16, out, outlen);
    return sw;
}

uint16_t fm15_tag_read_block(uint16_t p1p2, uint8_t *out, uint16_t *outlen, uint8_t reader, const uint8_t *key,
                                    const uint8_t *uid)
{
    uint8_t ret;
    uint16_t sw;

    fm15_tx[0] = 0x80;
    fm15_tx[1] = 0x85;
    fm15_tx[2] = p1p2 >> 8;
    fm15_tx[3] = p1p2;
    fm15_tx[4] = 11;
    fm15_tx[15] = reader;
    fm15_memmove(&fm15_tx[5], key, 6);
    fm15_memmove(&fm15_tx[11], uid, 4);
    fm15_encrypt_pad(&fm15_tx[5], fm15_tx[4], fm15_key, 16, &fm15_tx[5], &fm15_tx[4]);
    ret = fm15_transceive(fm15_tx, fm15_tx[4] + 5, fm15_rx, &fm15_rx_len, 1, 2000);
    if (ret == 0) {
        if (fm15_rx_len < 2)
            return SW_SHORT;
        sw = fm15_rx[fm15_rx_len - 2] << 8 | fm15_rx[fm15_rx_len - 1];
    } else {
        sw = fm15_err_sw(ret);
    }
    if (sw == SW_OK)
        fm15_decrypt_unpad(fm15_rx, fm15_rx_len - 2, fm15_key, 16, out, outlen);
    return sw;
}

/* P2 0x10, 0x11, 0x12: the tag's total, remaining and used length. */
uint16_t fm15_tag_read_value(uint16_t p1p2, uint8_t *out, uint16_t *outlen)
{
    uint8_t ret;
    uint16_t sw;

    fm15_tx[0] = 0x80;
    fm15_tx[1] = 0x79;
    fm15_tx[2] = p1p2 >> 8;
    fm15_tx[3] = p1p2;
    fm15_tx[4] = 0;
    fm15_encrypt_pad(&fm15_tx[5], fm15_tx[4], fm15_key, 16, &fm15_tx[5], &fm15_tx[4]);
    ret = fm15_transceive(fm15_tx, fm15_tx[4] + 5, fm15_rx, &fm15_rx_len, 1, 2000);
    if (ret == 0) {
        if (fm15_rx_len < 2)
            return SW_SHORT;
        sw = fm15_rx[fm15_rx_len - 2] << 8 | fm15_rx[fm15_rx_len - 1];
    } else {
        sw = fm15_err_sw(ret);
    }
    if (sw == SW_OK)
        fm15_decrypt_unpad(fm15_rx, fm15_rx_len - 2, fm15_key, 16, out, outlen);
    return sw;
}

uint16_t fm15_life_get(uint8_t *out, uint16_t *outlen)
{
    uint8_t ret;
    uint16_t sw;

    fm15_tx[0] = 0x80;
    fm15_tx[1] = 0x7B;
    fm15_tx[2] = 0x00;
    fm15_tx[3] = 0x00;
    fm15_tx[4] = 0;
    fm15_encrypt_pad(&fm15_tx[5], fm15_tx[4], fm15_key, 16, &fm15_tx[5], &fm15_tx[4]);
    ret = fm15_transceive(fm15_tx, fm15_tx[4] + 5, fm15_rx, &fm15_rx_len, 1, 2000);
    if (ret == 0) {
        if (fm15_rx_len < 2)
            return SW_SHORT;
        sw = fm15_rx[fm15_rx_len - 2] << 8 | fm15_rx[fm15_rx_len - 1];
    } else {
        sw = fm15_err_sw(ret);
    }
    if (sw == SW_OK)
        fm15_decrypt_unpad(fm15_rx, fm15_rx_len - 2, fm15_key, 16, out, outlen);
    return sw;
}

uint16_t fm15_life_dec(uint8_t len, const uint8_t *data, uint8_t *out, uint16_t *outlen)
{
    uint8_t ret;
    uint16_t sw;

    fm15_tx[0] = 0x80;
    fm15_tx[1] = 0x7D;
    fm15_tx[2] = 0x00;
    fm15_tx[3] = 0x00;
    fm15_tx[4] = len;
    fm15_memmove(&fm15_tx[5], data, len);
    fm15_encrypt_pad(&fm15_tx[5], fm15_tx[4], fm15_key, 16, &fm15_tx[5], &fm15_tx[4]);
    ret = fm15_transceive(fm15_tx, fm15_tx[4] + 5, fm15_rx, &fm15_rx_len, 1, 2000);
    if (ret == 0) {
        if (fm15_rx_len < 2)
            return SW_SHORT;
        sw = fm15_rx[fm15_rx_len - 2] << 8 | fm15_rx[fm15_rx_len - 1];
    } else {
        sw = fm15_err_sw(ret);
    }
    if (sw == SW_OK)
        fm15_decrypt_unpad(fm15_rx, fm15_rx_len - 2, fm15_key, 16, out, outlen);
    return sw;
}

static uint16_t fm15_challenge(int len, const uint8_t *data, uint8_t *rx, uint16_t *rxlen)
{
    uint8_t ret;

    fm15_tx[0] = 0x80;
    fm15_tx[1] = 0x71;
    fm15_tx[2] = 0x00;
    fm15_tx[3] = 0x00;
    fm15_tx[4] = 16;
    fm15_memmove(&fm15_tx[5], data, len);
    ret = fm15_transceive(fm15_tx, len + 5, rx, rxlen, 1, 2000);
    if (ret == 0) {
        if (*rxlen < 2)
            return SW_SHORT;
        return rx[*rxlen - 2] << 8 | rx[*rxlen - 1];
    }
    return fm15_err_sw(ret);
}

static uint16_t fm15_response(int len, const uint8_t *data, uint8_t *rx, uint16_t *rxlen)
{
    uint8_t ret;

    fm15_tx[0] = 0x84;
    fm15_tx[1] = 0x73;
    fm15_tx[2] = 0x01;
    fm15_tx[3] = 0x00;
    fm15_tx[4] = 8;
    fm15_memmove(&fm15_tx[5], data, len);
    ret = fm15_transceive(fm15_tx, len + 5, rx, rxlen, 1, 2000);
    if (ret == 0) {
        if (*rxlen < 2)
            return SW_SHORT;
        return rx[*rxlen - 2] << 8 | rx[*rxlen - 1];
    }
    return fm15_err_sw(ret);
}

/* Chip and board prove to each other that they know the key; what comes out is the session's key. */
static uint16_t fm15_session_open(uint8_t *key, uint16_t *keylen)
{
    uint8_t app_key[16];
    uint8_t challenge[16];
    uint8_t answer[16];
    uint8_t rx[32];
    uint16_t rxlen;
    uint16_t sw;
    uint8_t i;

    *keylen = 0;
    srand(fm15_seed);
    if (fm15_seed++ < 0)
        fm15_seed = 0;
    for (i = 0; i < 16; i++)
        challenge[i] = rand();
    fm15_get_chip_id(challenge);
    sw = fm15_challenge(16, challenge, rx, &rxlen);
    if (sw != SW_OK)
        return sw;
    fm15_get_key(app_key);
    des3_ecb_decrypt(key, rx, 8, app_key, 16);
    if (memcmp(key, &challenge[8], 8) != 0)
        return SW_BAD_ANSWER;
    fm15_memmove(answer, rx, 8);
    des3_ecb_encrypt(&answer[8], &rx[8], 8, app_key, 16);
    sw = fm15_response(8, &answer[8], rx, &rxlen);
    if (sw != SW_OK)
        return sw;
    des3_ecb_encrypt(key, answer, 16, app_key, 16);
    *keylen = 16;
    return sw;
}

uint8_t fm15_power_on(void)
{
    uint8_t buf[32];
    uint16_t len;
    uint16_t sw;
    uint8_t ret;
    uint16_t left;

    ret = fm15_send(FRAME_POWER_ON, NULL, 0);
    if (ret == 0) {
        for (left = 2000; left > 0; left--) {
            ret = fm15_recv(fm15_plain, &fm15_plain_len);
            if (ret == 0)
                break;
            rt_thread_mdelay(1);
        }
    }
    if (ret) {
        LOG_W("RFID", "rfid_mcu_power_on failed %d!\n", ret);
        return ret;
    }
    sw = fm15_chip_version(buf, &len);
    if (sw != SW_OK) {
        LOG_W("RFID", "get_chip_ver_sw failed sw=%x!\n", sw);
        return 2;
    }
    sw = fm15_session_open(fm15_plain, &fm15_plain_len);
    if (sw != SW_OK) {
        LOG_W("RFID", "rfid_auth_mcu failed 0x%x!\n", sw);
        return 251;
    }
    memcpy(fm15_key, fm15_plain, 16);
    sw = fm15_reader_set(0, 0, 15, fm15_reader_cfg, 0x29, 0, buf, &len);
    if (sw != SW_OK)
        LOG_W("RFID", "set_tag_reader 0x%x error ret = %x\n", 0x29, sw);
    return 0;
}

uint8_t fm15_power_up(void)
{
    rt_pin_mode(SDA, PIN_OPEN_DRAIN);
    rt_pin_mode(SCL, PIN_OPEN_DRAIN);
    rt_pin_write(SCL, 1);
    rt_pin_write(SDA, 1);
    rt_pin_mode(25, PIN_OPEN_DRAIN);
    rt_pin_mode(64, PIN_OPEN_DRAIN);
    rt_pin_write(25, 1);
    rt_pin_write(64, 1);
    if (!inited) {
        inited = 1;
        rt_mutex_init(&i2c_lock, "i2c", RT_IPC_FLAG_PRIO);
    }
    if (fm15_power_on() != 0)
        return 1;
    session_ok = 1;
    return 0;
}

/* These two status words mean that the session is gone: open it again. */
void rfid_auth_check(int sw)
{
    if (sw == 0x6985 || sw == 0x6A88) {
        LOG_W("RFID", "%s sw=%x error!!", __func__, sw);
        session_ok = 0;
        if (fm15_power_on() == 0)
            session_ok = 1;
    }
}

uint8_t rfid_detect_tag(struct fm15_tag *tag)
{
    struct fm15_tag_info *info = &tag->info;
    uint16_t reader = tag->reader;
    uint16_t sw;

    if (!session_ok) {
        LOG_I("RFID", "%s re-auth", __func__);
        if (fm15_power_on() == 0)
            session_ok = 1;
    }
    sw = fm15_tag_detect(0xFF00, reader, info);
    if (sw == SW_OK)
        return 0;
    if (sw == SW_NO_TAG)
        return 2;
    rfid_auth_check(sw);
    return 1;
}

#define BCD_VALUE(b)                                                                                                   \
    ((b[0] >> 4) * 10000000 + (b[0] & 0xF) * 1000000 + (b[1] >> 4) * 100000 + (b[1] & 0xF) * 10000 +                  \
     (b[2] >> 4) * 1000 + (b[2] & 0xF) * 100 + (b[3] >> 4) * 10 + (b[3] & 0xF))

/* A MIFARE tag's blocks 4 to 6 under a key made of its UID; any other tag's pages 0 to 4 as hexadecimal text, and its
 * lengths and life. The ticks were for a debug line. */
uint8_t fm15_tag_read(struct fm15_tag *tag)
{
    uint8_t reader = tag->reader;
    uint8_t key[8];
    uint8_t block[16];
    uint8_t buf[24];
    uint8_t *atqa = tag->info.atqa;
    uint8_t *uid = tag->info.uid;
    uint16_t len;
    uint16_t sw;
    uint8_t i;

    if (atqa[0] == 4 && atqa[1] == 0 && tag->info.sak == 8) {
        rfid_derive_key(uid, key);
        sw = fm15_tag_read_block(0xFF84, buf, &len, reader, key, uid);
        if (sw != SW_OK) {
            rfid_auth_check(sw);
            return 1;
        }
        rfid_block_decrypt(buf, block);
        memcpy(&tag->data[0], block, 16);
        sw = fm15_tag_read_block(0xFF85, buf, &len, reader, key, uid);
        if (sw != SW_OK) {
            rfid_auth_check(sw);
            return 2;
        }
        rfid_block_decrypt(buf, block);
        memcpy(&tag->data[16], block, 16);
        sw = fm15_tag_read_block(0xFF86, buf, &len, reader, key, uid);
        if (sw != SW_OK) {
            rfid_auth_check(sw);
            return 3;
        }
        rfid_block_decrypt(buf, block);
        memcpy(&tag->data[32], block, 8);
        return 0;
    }
    rt_tick_get();
    for (i = 0; i < 5; i++) {
        sw = fm15_tag_read_page(0xFF80 | i, &buf[i * 4], &len, uid, reader);
        if (sw != SW_OK) {
            rfid_auth_check(sw);
            return 16;
        }
    }
    for (i = 0; i < 20; i++) {
        uint8_t high = buf[i] >> 4;
        uint8_t low = buf[i] & 0xF;

        tag->data[i * 2] = high > 9 ? high + 'A' - 10 : high + '0';
        tag->data[i * 2 + 1] = low > 9 ? low + 'A' - 10 : low + '0';
    }
    rt_tick_get();
    sw = fm15_tag_auth(0xFF81, reader, buf, &len, uid);
    if (sw != SW_OK) {
        rfid_auth_check(sw);
        return 6;
    }
    rt_tick_get();
    if (fm15_tag_read_value(0x10, buf, &len) != SW_OK)
        return 3;
    tag->total = BCD_VALUE(buf) * 1000;
    rt_tick_get();
    if (fm15_tag_read_value(0x11, buf, &len) != SW_OK)
        return 3;
    tag->unused_pct = BCD_VALUE(buf);
    rt_tick_get();
    if (fm15_tag_read_value(0x12, buf, &len) != SW_OK)
        return 3;
    tag->used = BCD_VALUE(buf);
    rt_tick_get();
    if (fm15_life_get(buf, &len) != SW_OK)
        return 3;
    tag->life = ((uint32_t)buf[0] << 24) + ((uint32_t)buf[1] << 16) + ((uint32_t)buf[2] << 8) + (uint32_t)buf[3];
    return 0;
}

/* Writes what was used and the percentage left; a tag past 110 % loses its life count. */
uint8_t fm15_life_update(struct fm15_tag *tag, uint32_t used)
{
    uint8_t buf[12];
    uint8_t back[12];
    uint16_t back_len, len;
    uint32_t total, limit, left;
    uint16_t sw;

    sw = fm15_tag_auth(0xFF81, tag->reader, back, &back_len, tag->info.uid);
    if (sw != SW_OK) {
        rfid_auth_check(sw);
        return 6;
    }
    total = tag->total;
    if (total == 0)
        return 5;
    limit = total * 103 / 100;
    if (limit > used)
        left = (limit - used) * 100 / limit;
    else
        left = 0;
    if (tag->used != used) {
        fm15_to_bcd(buf, used);
        sw = fm15_tag_write(0x12, 4, buf);
        if (sw != SW_OK) {
            LOG_I("RFID", "write used sw:%x", sw);
            return 3;
        }
        tag->used = used;
    }
    if (tag->unused_pct != left) {
        fm15_to_bcd(buf, left);
        sw = fm15_tag_write(0x11, 4, buf);
        if (sw != SW_OK) {
            LOG_I("RFID", "write unused sw:%x", sw);
            return 3;
        }
        tag->unused_pct = left;
    }
    if (used > total * 110 / 100 && tag->life != 0) {
        sw = fm15_life_get(buf, &len);
        if (sw != SW_OK) {
            LOG_I("RFID", "get life sw:%x", sw);
            return 3;
        }
        if (len != 4) {
            LOG_W("RFID", "get life error dlen:%d", len);
            return 3;
        }
        if (buf[0] != 0 || buf[1] != 0 || buf[2] != 0 || buf[3] != 0) {
            sw = fm15_life_dec(4, buf, back, &back_len);
            if (sw != SW_OK) {
                LOG_I("RFID", "dec life sw:%x", sw);
                return 3;
            }
            if (back_len != 4) {
                LOG_W("RFID", "get life error dlen:%d", len);
                return 3;
            }
            if (back[0] != 0 || back[1] != 0 || back[2] != 0 || back[3] != 0) {
                LOG_W("RFID", "get life error count:Non-zero");
                return 3;
            }
            tag->life = 0;
        }
    }
    return 0;
}

/* Chooses the reader's antenna for a channel. */
int rfid_reader_select(uint8_t ch)
{
    if (ch < 2) {
        rt_pin_write(64, 1);
        rt_pin_write(25, 0);
    } else {
        rt_pin_write(25, 1);
        rt_pin_write(64, 0);
    }
    return 0;
}

void rfid_data_show(const uint8_t *data)
{
    const char *name[] = {"year", "month", "day", "supplier", "batch", "mat id", "color", "len", "number", "reserve"};
    const uint8_t *at[] = {data + 3, data, data + 1, data + 5, data + 9, data + 11, data + 17, data + 24, data + 28, data + 34};
    uint8_t len[] = {2, 1, 2, 4, 2, 6, 7, 4, 6, 6};

    log_printf(0, "------------base 0x%x info-------------\n", data);
    for (uint8_t i = 0; i < 10; i++) {
        log_printf(0, "%s is ", name[i]);
        for (uint8_t n = 0; n < len[i]; n++)
            log_printf(0, "%c", at[i][n]);
        log_printf(0, "\n");
    }
}

static int rfid(int argc, char **argv)
{
    rt_tick_t start;
    uint8_t ch;
    uint32_t used;
    int i;

    if (argc > 1) {
        if (strcmp(argv[1], "init") == 0) {
            if (fm15_power_up() == 0)
                log_printf(0, "rfid_init ok\n");
        } else if (strcmp(argv[1], "search") == 0) {
            fm15_tag_at = &fm15_tag;
            fm15_tag_at->reader = 0x29;
            rt_pin_write(25, 0);
            start = rt_tick_get();
            if (rfid_detect_tag(fm15_tag_at) == 0)
                log_printf(0, "rfid_search ok,tick=%d\n", rt_tick_get() - start);
        } else if (strcmp(argv[1], "read") == 0) {
            ch = atoi(argv[2]);
            fm15_tag_at = &fm15_tag;
            fm15_tag_at->reader = 0x29;
            rfid_reader_select(ch);
            for (i = 0; i < 5; i++) {
                if (rfid_detect_tag(fm15_tag_at) == 0)
                    break;
            }
            if (i == 5)
                return 0;
            start = rt_tick_get();
            if (fm15_tag_read(fm15_tag_at) == 0) {
                log_printf(0, "read ok,tick=%d\n", rt_tick_get() - start);
                rfid_data_show(fm15_tag_at->data);
                log_printf(0, "total=%dmm, percent=%d, used=%dmm, life=%x\n", fm15_tag_at->total,
                           fm15_tag_at->unused_pct, fm15_tag_at->used, fm15_tag_at->life);
            }
        } else if (strcmp(argv[1], "margin") == 0) {
            ch = atoi(argv[2]);
            used = atoi(argv[3]);
            fm15_tag_at = &fm15_tag;
            fm15_tag_at->reader = 0x29;
            rfid_reader_select(ch);
            for (i = 0; i < 5; i++) {
                if (rfid_detect_tag(fm15_tag_at) == 0)
                    break;
            }
            if (i == 5)
                return 0;
            if (fm15_tag_read(fm15_tag_at) == 0) {
                if (used > 500000)
                    used = 500000;
                log_printf(0, "margin write used=%dmm\n", used);
                rfid_data_show(fm15_tag_at->data);
                start = rt_tick_get();
                fm15_tag_at->total = 322000;
                if (fm15_life_update(fm15_tag_at, used) == 0)
                    log_printf(0, "margin ok,tick=%d\n", rt_tick_get() - start);
            }
        }
    } else {
        log_printf(0, "Usage: \n");
        log_printf(0, "rfid <init>  --init\n");
        log_printf(0, "rfid <search> <ch> --search tag uid\n");
        log_printf(0, "rfid <read> <ch> --read tag info\n");
        log_printf(0, "rfid <margin> <ch> <used mm> --write tag used_mm\n");
    }
    return 0;
}
CONSOLE_COMMAND(rfid, "rfid [init/search/read/margin]");
