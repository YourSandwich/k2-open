/* CFS main board reference: DES, triple DES and the FM15L013 secure-element driver of cfs0_153
 * (0x080133d8-0x08015db3). The DES part follows mbed TLS, see src/des_fm15/des.c. GPLv3. */
#ifndef DES_FM15_H
#define DES_FM15_H

#include <stddef.h>
#include <stdint.h>

#include "fm15_tag.h"
#include "init_flags.h"

int printf(const char *format, ...);
/* The Arm run-time ABI helpers (IHI 0043) stock calls: copies, the aligned copy and clear of word-aligned buffers. */
void __aeabi_memcpy(void *dest, const void *src, size_t n);
void __aeabi_memcpy4(void *dest, const void *src, size_t n);
void __aeabi_memclr4(void *dest, size_t n);
int memcmp(const void *a, const void *b, size_t n);
void *calloc(size_t count, size_t n);
void free(void *p);

typedef struct {
    uint32_t sk[32];
} des_context;

typedef struct {
    uint32_t sk[96];
} des3_context;

extern const uint32_t des_sb[8][64];
extern const uint32_t des_lhs[16];
extern const uint32_t des_rhs[16];
extern const uint8_t des_weak_keys[16][8];
extern const uint8_t des_test_plain[32];
extern const uint8_t des_test_key[16] __attribute__((aligned(4)));
extern const uint8_t des_test_cipher[32];

void des_init(des_context *ctx);
void des_free(des_context *ctx);
void des3_init(des3_context *ctx);
void des3_free(des3_context *ctx);
int des_key_check_weak(const uint8_t key[8]);
void des_setkey(uint32_t sk[32], const uint8_t key[8]);
int des_setkey_enc(des_context *ctx, const uint8_t key[8]);
int des_setkey_dec(des_context *ctx, const uint8_t key[8]);
void des3_set2key(uint32_t esk[96], uint32_t dsk[96], const uint8_t key[16]);
int des3_set2key_enc(des3_context *ctx, const uint8_t key[16]);
int des3_set2key_dec(des3_context *ctx, const uint8_t key[16]);
void des3_set3key(uint32_t esk[96], uint32_t dsk[96], const uint8_t key[24]);
int des3_set3key_enc(des3_context *ctx, const uint8_t key[24]);
int des3_set3key_dec(des3_context *ctx, const uint8_t key[24]);
int des_crypt_ecb(des_context *ctx, const uint8_t in[8], uint8_t out[8]);
int des_crypt_cbc(des_context *ctx, int mode, uint32_t len, uint8_t iv[8], const uint8_t *in, uint8_t *out);
int des3_crypt_ecb(des3_context *ctx, const uint8_t in[8], uint8_t out[8]);
int des3_crypt_cbc(des3_context *ctx, int mode, uint32_t len, uint8_t iv[8], const uint8_t *in, uint8_t *out);
uint32_t des_ecb_encrypt(uint8_t *out, const uint8_t *in, uint32_t len, const uint8_t key[8]);
int des_ecb_decrypt(uint8_t *out, const uint8_t *in, uint32_t len, const uint8_t key[8]);
uint32_t des_cbc_encrypt(uint8_t *out, const uint8_t *in, uint32_t len, const uint8_t key[8], uint8_t *iv);
int des_cbc_decrypt(uint8_t *out, const uint8_t *in, uint32_t len, const uint8_t key[8], uint8_t *iv);
uint32_t des3_ecb_encrypt(uint8_t *out, const uint8_t *in, uint32_t len, const uint8_t *key, int keylen);
int des3_ecb_decrypt(uint8_t *out, const uint8_t *in, uint32_t len, const uint8_t *key, int keylen);
uint32_t des3_cbc_encrypt(uint8_t *out, const uint8_t *in, uint32_t len, const uint8_t *key, int keylen,
                          uint8_t *iv);
int des3_cbc_decrypt(uint8_t *out, const uint8_t *in, uint32_t len, const uint8_t *key, int keylen, uint8_t *iv);
void des_self_test(void);
void des_zeroize(void *buf, size_t n);

/* RT-Thread v5.0.2 (commit 4fc88fa8) as the driver calls it, until the board includes the upstream headers. */
typedef signed long rt_base_t;          /* include/rtdef.h:102 */
typedef rt_base_t rt_err_t;             /* include/rtdef.h:140 */
typedef int8_t rt_int8_t;               /* include/rtdef.h:107 */
typedef int32_t rt_int32_t;             /* include/rtdef.h:109 */
typedef uint8_t rt_uint8_t;             /* include/rtdef.h:110 */
typedef uint32_t rt_uint32_t;           /* include/rtdef.h:112 */
struct rt_mutex;                        /* include/rtdef.h:1004, 0x2c bytes in this build */
typedef struct rt_mutex *rt_mutex_t;    /* include/rtdef.h:1016 */
#define RT_IPC_FLAG_PRIO 0x01           /* include/rtdef.h:967 */
#define RT_WAITING_FOREVER (-1)         /* include/rtdef.h:973 */
#define PIN_MODE_OUTPUT 0x00            /* components/drivers/include/drivers/pin.h:33 */
#define PIN_MODE_INPUT 0x01             /* components/drivers/include/drivers/pin.h:34 */
rt_err_t rt_thread_mdelay(rt_int32_t ms);                                   /* include/rtthread.h:161 */
rt_err_t rt_mutex_init(rt_mutex_t mutex, const char *name, rt_uint8_t flag); /* include/rtthread.h:371 */
rt_err_t rt_mutex_take(rt_mutex_t mutex, rt_int32_t timeout);               /* include/rtthread.h:381 */
rt_err_t rt_mutex_release(rt_mutex_t mutex);                                /* include/rtthread.h:385 */
int rt_kprintf(const char *fmt, ...);                                       /* include/rtthread.h:649 */
void rt_pin_mode(rt_base_t pin, rt_uint8_t mode);       /* components/drivers/include/drivers/pin.h:82 */
void rt_pin_write(rt_base_t pin, rt_uint8_t value);     /* components/drivers/include/drivers/pin.h:83 */
rt_int8_t rt_pin_read(rt_base_t pin);                   /* components/drivers/include/drivers/pin.h:84 */
void rt_hw_us_delay(rt_uint32_t us);                    /* include/rthw.h:161 */

/* GD32F30x SPL: the RCU enable of GPIOB, GPIOC and GPIOD (APB2EN bits 3-5, the SPL's RCU_REGIDX_BIT form). */
void rcu_periph_clock_enable(uint32_t periph);

/* The C library and app functions the driver calls; rows in firmware/cfs/functions_des_fm15.tsv pin the app ones. */
void srand(unsigned int seed);
int rand(void);

/* Transport results: the chip's frame status, or these. */
enum {
    FM15_OK = 0,
    FM15_BUSY = 4,
    FM15_ERR_NACK = 12,
    FM15_ERR_LEN = 13,
    FM15_ERR_SUM = 14,
};

extern uint8_t fm15_session_ok;
extern uint8_t fm15_inited;
extern uint16_t fm15_plain_len;
extern uint16_t fm15_rx_len;
extern uint32_t fm15_seed;
extern rt_base_t fm15_pins[2];
extern uint8_t fm15_reader_cfg[15];
extern uint8_t fm15_plain[64];
extern uint8_t fm15_tx[261];
extern uint8_t fm15_rx[64];
extern struct rt_mutex fm15_i2c_lock;

void fm15_dump(uint16_t n, const uint8_t *buf);
int fm15_get_key(uint8_t key[16]);
int fm15_get_chip_id(uint32_t id[2]);
void fm15_i2c_stop(void);
void fm15_i2c_start(void);
void *fm15_memmove(void *dst, const void *src, int n);
uint16_t fm15_err_sw(int err);
void fm15_to_bcd(uint8_t out[4], uint32_t value);
void fm15_sda_out(void);
void fm15_sda_in(void);
void fm15_i2c_write(uint8_t byte, uint8_t *ack);
void fm15_i2c_read_ack(uint8_t *byte);
void fm15_encrypt_pad(const uint8_t *in, uint32_t len, const uint8_t *key, int keylen, uint8_t *buf,
                      uint8_t *outlen);
void fm15_decrypt_unpad(const uint8_t *in, uint32_t len, const uint8_t *key, int keylen, uint8_t *out,
                        uint16_t *outlen);
uint8_t fm15_i2c_read_nack(void);
uint8_t rfid_fm15l013_check(void);
uint8_t fm15_send(uint8_t type, const uint8_t *data, uint16_t len);
uint8_t fm15_recv(uint8_t *data, uint16_t *len);
int fm15_transceive(const uint8_t *tx, uint16_t txlen, uint8_t *rx, uint16_t *rxlen, int wait_ms, uint32_t budget);
uint16_t fm15_tag_detect(uint16_t p1p2, uint8_t reader, struct fm15_tag_info *info);
uint16_t fm15_ins75_byte(uint32_t unused, uint16_t p1p2, uint8_t value);
uint16_t fm15_tag_write(uint16_t p1p2, uint8_t len, const uint8_t *data);
uint16_t fm15_tag_auth(uint16_t p1p2, uint8_t reader, uint8_t *out, uint16_t *outlen, const uint8_t uid[7]);
uint16_t fm15_tag_read_page(uint32_t p1p2, uint8_t *out, uint16_t *outlen, const uint8_t uid[7], uint8_t reader);
uint16_t fm15_tag_write_ext(uint32_t p1p2, uint8_t len, const uint8_t *data, uint32_t unused1, uint32_t unused2,
                            const uint8_t uid[7], uint8_t extra);
uint16_t fm15_chip_version(uint8_t *out, uint16_t *outlen);
uint16_t fm15_ins85_short(uint16_t p1p2, uint8_t *out, uint16_t *outlen, uint8_t reader, const uint8_t key[6]);
uint16_t fm15_reader_set(uint8_t p1, uint8_t p2, uint8_t len, const uint8_t *data, uint8_t reg, uint8_t value,
                         uint8_t *out, uint16_t *outlen);
uint16_t fm15_tag_read_block(uint16_t p1p2, uint8_t *out, uint16_t *outlen, uint8_t reader, const uint8_t key[6],
                             const uint8_t uid[4]);
uint16_t fm15_tag_read_value(uint16_t p1p2, uint8_t *out, uint16_t *outlen);
uint16_t fm15_life_get(uint8_t *out, uint16_t *outlen);
uint16_t fm15_life_dec(uint8_t len, const uint8_t *data, uint8_t *out, uint16_t *outlen);
uint16_t fm15_auth_challenge(int len, const uint8_t *data, uint8_t *rx, uint16_t *rxlen);
uint16_t fm15_auth_response(int len, const uint8_t *data, uint8_t *rx, uint16_t *rxlen);
int fm15_session_open(uint8_t key[16], uint16_t *keylen);
int fm15_life_check(struct fm15_tag *tag);
int fm15_power_on(void);
void rfid_auth_check(int sw);
int fm15_life_empty(struct fm15_tag *tag);

#endif
