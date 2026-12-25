/* The FM15L013 functions the CFS boards share, cfs0_153's and the CFS-Pro's cfs6_236: APDU functions on each board's
 * own bus layer and sw_at, then tag detect and life update on its LOG_I and LOG_W. Never compiled alone: each board's
 * FM15 file includes it once after its fm15_transceive. GPLv3. */
#include "des_fm15.h"

#define SW_OK 0x9000

static inline void apdu_head(uint8_t cla, uint8_t ins, uint16_t p1p2, uint8_t lc)
{
    fm15_tx[0] = cla;
    fm15_tx[1] = ins;
    fm15_tx[2] = (uint8_t)(p1p2 >> 8);
    fm15_tx[3] = (uint8_t)p1p2;
    fm15_tx[4] = lc;
}

/* Pads fm15_tx's data (Lc bytes) and encrypts it under fm15_key, sends it and returns the reply's status word. */
static inline uint16_t secure_xfer(uint32_t budget)
{
    int ret;

    fm15_encrypt_pad(fm15_tx + 5, fm15_tx[4], fm15_key, 16, fm15_tx + 5, &fm15_tx[4]);
    ret = fm15_transceive(fm15_tx, (uint16_t)(fm15_tx[4] + 5), fm15_rx, &fm15_rx_len, 1, budget);
    return ret == 0 ? sw_at(fm15_rx, fm15_rx_len) : fm15_err_sw(ret);
}

/* Overlap-safe copy; NULL, without copying, when a pointer is NULL or n is 0. */
void *fm15_memmove(void *dst, const void *src, int n)
{
    uint8_t *d = dst;
    const uint8_t *s = src;

    if (dst == NULL || src == NULL || n == 0)
        return NULL;
    if (s < d && d < s + n) {
        while (n-- != 0)
            d[n] = s[n];
        return dst;
    }
    while (n-- != 0)
        *d++ = *s++;
    return dst;
}

/* A transport result as the status word the APDU functions return. */
uint16_t fm15_err_sw(int err)
{
    switch (err) {
    case 1:
        return 0xFFE6;
    case 2:
        return 0xFFE7;
    case 11:
        return 0xFFE1;
    case FM15_ERR_NACK:
        return 0xFFE2;
    case FM15_ERR_LEN:
        return 0xFFE3;
    case FM15_ERR_SUM:
        return 0xFFE4;
    default:
        return 0xFFE5;
    }
}

/* value's last eight decimal digits, two per byte, most significant first. */
void fm15_to_bcd(uint8_t out[4], uint32_t value)
{
    uint8_t digit[8] = {0};
    int i;

    for (i = 0; i < 8; i++) {
        digit[i] = (uint8_t)(value % 10);
        value /= 10;
    }
    out[0] = (uint8_t)(digit[6] + digit[7] * 16);
    out[1] = (uint8_t)(digit[4] + digit[5] * 16);
    out[2] = (uint8_t)(digit[2] + digit[3] * 16);
    out[3] = (uint8_t)(digit[0] + digit[1] * 16);
}

/* ISO/IEC 9797-1 padding method 2 (0x80, then zeros; 1 to 8 bytes), then triple DES ECB, back into buf. */
void fm15_encrypt_pad(const uint8_t *in, uint32_t len, const uint8_t *key, int keylen, uint8_t *buf,
                      uint8_t *outlen)
{
    const uint8_t pad[8] = {0x80};
    uint8_t enc[32];
    uint32_t n = 8 - (len & 7);

    fm15_memmove(buf, in, (int)len);
    fm15_memmove(buf + len, pad, (int)n);
    *outlen = (uint8_t)(len + n);
    des3_ecb_encrypt(enc, buf, (uint8_t)(len + n), key, keylen);
    fm15_memmove(buf, enc, *outlen);
}

/* INS 0x7F: writes len data bytes; the reply is a bare status word, read into fm15_plain. */
uint16_t fm15_tag_write(uint16_t p1p2, uint8_t len, const uint8_t *data)
{
    int ret;

    apdu_head(0x80, 0x7F, p1p2, len);
    fm15_memmove(fm15_tx + 5, data, len);
    fm15_encrypt_pad(fm15_tx + 5, fm15_tx[4], fm15_key, 16, fm15_tx + 5, &fm15_tx[4]);
    ret = fm15_transceive(fm15_tx, (uint16_t)(fm15_tx[4] + 5), fm15_plain, &fm15_plain_len, 1, 2000);
    return ret == 0 ? sw_at(fm15_plain, fm15_plain_len) : fm15_err_sw(ret);
}

/* INS 0x79 on the tag uid at reader; P2 bit 7 set and P1 not 0, else 0xFFE8. */
uint16_t fm15_tag_read_page(uint32_t p1p2, uint8_t *out, uint16_t *outlen, const uint8_t uid[7], uint8_t reader)
{
    uint16_t sw;

    if ((p1p2 & 0x80) == 0 || p1p2 >> 8 == 0)
        return 0xFFE8;
    apdu_head(0x80, 0x79, (uint16_t)p1p2, 8);
    fm15_tx[12] = reader;
    fm15_memmove(fm15_tx + 5, uid, 7);
    sw = secure_xfer(2000);
    if (sw == SW_OK)
        fm15_decrypt_unpad(fm15_rx, (uint8_t)fm15_rx_len - 2, fm15_key, 16, out, outlen);
    return sw;
}

/* In plain: SELECT the applet "Temporary.MF", GET DATA F1 (the version, into out), SELECT the MF. */
uint16_t fm15_chip_version(uint8_t *out, uint16_t *outlen)
{
    static const char aid[12] = {'T', 'e', 'm', 'p', 'o', 'r', 'a', 'r', 'y', '.', 'M', 'F'};
    uint16_t sw;
    int ret, i;

    apdu_head(0x00, 0xA4, 0x0400, 12);
    for (i = 0; i < 12; i++)
        fm15_tx[5 + i] = (uint8_t)aid[i];
    ret = fm15_transceive(fm15_tx, 17, fm15_rx, &fm15_rx_len, 1, 2000);
    sw = ret == 0 ? sw_at(fm15_rx, fm15_rx_len) : fm15_err_sw(ret);
    if (sw != SW_OK)
        return sw;
    apdu_head(0x80, 0xCA, 0x00F1, 10);
    ret = fm15_transceive(fm15_tx, 5, fm15_rx, &fm15_rx_len, 1, 2000);
    sw = ret == 0 ? sw_at(fm15_rx, fm15_rx_len) : fm15_err_sw(ret);
    if (sw != SW_OK)
        return sw;
    *outlen = fm15_rx_len;
    __aeabi_memcpy(out, fm15_rx, (size_t)fm15_rx_len - 2);
    apdu_head(0x00, 0xA4, 0x0000, 0);
    ret = fm15_transceive(fm15_tx, 5, fm15_rx, &fm15_rx_len, 1, 2000);
    return ret == 0 ? sw_at(fm15_rx, fm15_rx_len) : fm15_err_sw(ret);
}

/* INS 0x70: len data bytes, then reg and value. */
uint16_t fm15_reader_set(uint8_t p1, uint8_t p2, uint8_t len, const uint8_t *data, uint8_t reg, uint8_t value,
                         uint8_t *out, uint16_t *outlen)
{
    uint16_t sw;

    apdu_head(0x80, 0x70, (uint16_t)(p1 << 8 | p2), (uint8_t)(len + 2));
    fm15_memmove(fm15_tx + 5, data, len);
    fm15_tx[len + 5] = reg;
    fm15_tx[len + 6] = value;
    sw = secure_xfer(2000);
    if (sw == SW_OK)
        fm15_decrypt_unpad(fm15_rx, (uint8_t)fm15_rx_len - 2, fm15_key, 16, out, outlen);
    return sw;
}

/* INS 0x85: a MIFARE block read with a 6-byte key, the 4-byte uid and the reader. */
uint16_t fm15_tag_read_block(uint16_t p1p2, uint8_t *out, uint16_t *outlen, uint8_t reader, const uint8_t key[6],
                             const uint8_t uid[4])
{
    uint16_t sw;

    apdu_head(0x80, 0x85, p1p2, 11);
    fm15_tx[15] = reader;
    fm15_memmove(fm15_tx + 5, key, 6);
    fm15_memmove(fm15_tx + 11, uid, 4);
    sw = secure_xfer(2000);
    if (sw == SW_OK)
        fm15_decrypt_unpad(fm15_rx, (uint8_t)fm15_rx_len - 2, fm15_key, 16, out, outlen);
    return sw;
}

/* INS 0x79 with no data: P2 0x10-0x12 read the tag's total, remaining and used values. */
uint16_t fm15_tag_read_value(uint16_t p1p2, uint8_t *out, uint16_t *outlen)
{
    uint16_t sw;

    apdu_head(0x80, 0x79, p1p2, 0);
    sw = secure_xfer(2000);
    if (sw == SW_OK)
        fm15_decrypt_unpad(fm15_rx, (uint8_t)fm15_rx_len - 2, fm15_key, 16, out, outlen);
    return sw;
}

/* INS 0x7B: the tag's life count. */
uint16_t fm15_life_get(uint8_t *out, uint16_t *outlen)
{
    uint16_t sw;

    apdu_head(0x80, 0x7B, 0x0000, 0);
    sw = secure_xfer(2000);
    if (sw == SW_OK)
        fm15_decrypt_unpad(fm15_rx, (uint8_t)fm15_rx_len - 2, fm15_key, 16, out, outlen);
    return sw;
}

/* INS 0x7D: decrements the life count given as len data bytes. */
uint16_t fm15_life_dec(uint8_t len, const uint8_t *data, uint8_t *out, uint16_t *outlen)
{
    uint16_t sw;

    apdu_head(0x80, 0x7D, 0x0000, len);
    fm15_memmove(fm15_tx + 5, data, len);
    sw = secure_xfer(2000);
    if (sw == SW_OK)
        fm15_decrypt_unpad(fm15_rx, (uint8_t)fm15_rx_len - 2, fm15_key, 16, out, outlen);
    return sw;
}

static inline uint32_t bcd8(const uint8_t b[4])
{
    return (b[0] >> 4) * 10000000u + (b[0] & 0xF) * 1000000u + (b[1] >> 4) * 100000u + (b[1] & 0xF) * 10000u +
           (b[2] >> 4) * 1000u + (b[2] & 0xF) * 100u + (b[3] >> 4) * 10u + (b[3] & 0xFu);
}

/* Re-opens the session if needed, then detects the tag at tag->reader into tag->info: 0 found, 2 none (0x9EF5),
 * 1 otherwise. */
int rfid_detect_tag(struct fm15_tag *tag)
{
    uint16_t reader = tag->reader;
    uint16_t sw;

    if (fm15_session_ok == 0) {
        LOG_I("%s re-auth", "rfid_detect_tag");
        if (fm15_power_on() == 0)
            fm15_session_ok = 1;
    }
    sw = fm15_tag_detect(0xFF00, (uint8_t)reader, &tag->info);
    if (sw == SW_OK)
        return 0;
    if (sw == 0x9EF5)
        return 2;
    rfid_auth_check(sw);
    return 1;
}

/* Writes used and the share left of 103 % of the total when they changed; past 110 % with life still set, reads
 * the life count and decrements it to zero. 0; 6 no tag auth; 5 no total; 3 a failed step. */
int fm15_life_update(struct fm15_tag *tag, uint32_t used)
{
    uint8_t buf[4], back[4];
    uint16_t len, back_len;
    uint32_t total, limit, left;
    uint16_t sw;

    sw = fm15_tag_auth(0xFF81, (uint8_t)tag->reader, back, &back_len, tag->info.uid);
    if (sw != SW_OK) {
        rfid_auth_check(sw);
        return 6;
    }
    total = tag->total;
    if (total == 0)
        return 5;
    limit = total * 103 / 100;
    left = used < limit ? (limit - used) * 100 / limit : 0;
    if (tag->used != used) {
        fm15_to_bcd(buf, used);
        sw = fm15_tag_write(0x12, 4, buf);
        if (sw != SW_OK) {
            LOG_I("write used sw:%x", sw);
            return 3;
        }
        tag->used = used;
    }
    if (tag->unused_pct != left) {
        fm15_to_bcd(buf, left);
        sw = fm15_tag_write(0x11, 4, buf);
        if (sw != SW_OK) {
            LOG_I("write unused sw:%x", sw);
            return 3;
        }
        tag->unused_pct = left;
    }
    if (used <= total * 110 / 100 || tag->life == 0)
        return 0;
    sw = fm15_life_get(buf, &len);
    if (sw != SW_OK) {
        LOG_I("get life sw:%x", sw);
        return 3;
    }
    if (len == 4) {
        if (buf[0] == 0 && buf[1] == 0 && buf[2] == 0 && buf[3] == 0)
            return 0;
        sw = fm15_life_dec(4, buf, back, &back_len);
        if (sw != SW_OK) {
            LOG_I("dec life sw:%x", sw);
            return 3;
        }
        if (back_len == 4) {
            if (back[0] == 0 && back[1] == 0 && back[2] == 0 && back[3] == 0) {
                tag->life = 0;
                return 0;
            }
            LOG_W("get life error count:Non-zero");
            return 3;
        }
    }
    LOG_W("get life error dlen:%d", len);
    return 3;
}
