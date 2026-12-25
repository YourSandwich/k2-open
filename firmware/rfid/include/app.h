/* RFID board (rfd0_010) reference: the app's globals and functions. Names are ours unless the image gives them
 * (notes/boards/rfd0_010.md); each definition's stock address is in firmware/rfid/functions.tsv. GPLv3. */
#ifndef APP_H
#define APP_H

#include <stdint.h>

/* The cached tag record, 40 bytes as GET_RFID sends them; field names from the image's own print table. */
typedef struct __attribute__((packed)) {
    uint8_t month;
    uint16_t day;
    uint16_t year;
    uint32_t supplier;
    uint16_t batch;
    uint8_t mat_id[6];
    uint8_t color[7];
    uint32_t len;
    uint8_t number[6];
    uint8_t reserve[6];
} rfid_info_t;

struct __FILE;
typedef struct __FILE FILE;
int printf(const char *format, ...);
void *memcpy(void *dst, const void *src, unsigned int n);
void *memset(void *dst, int c, unsigned int n);

/* The record's storage: rfid_init_info_read clears 41 bytes from its start; no code reads the 41st. */
typedef union {
    rfid_info_t info;
    uint8_t raw[41];
} rfid_store_t;

extern rfid_store_t rfid_store;
extern uint8_t rfid_info_valid;
extern uint8_t rfid_poll_state;
extern uint8_t rx_head[2];
extern uint8_t rx_head_state;
extern float fac_ms;
extern float fac_us;
/* A host frame after its 0xF7 start byte, 105 bytes as the frame machine copies it (0x080041d4-0x080041d6). */
typedef struct {
    uint8_t addr;
    uint8_t len;
    uint8_t state;
    uint8_t cmd;
    uint8_t data[100];
    uint8_t crc;
} frame_t;

typedef struct {
    uint8_t step;
    uint8_t left;
    frame_t frame;
} rx_frame_t;

extern rx_frame_t rx_frame;
extern uint32_t rx_idle_ticks;
extern uint32_t delay_count;

void i2c_gpio_init(void);
void i2c_start(void);
void i2c_stop(void);
void i2c_write_byte(uint8_t data, uint8_t *ack);
void i2c_read_byte(uint8_t *data, uint8_t nack);
void delay_ms(uint32_t nms);
void delay_us(uint32_t nus);
void systick_config(void);
void led_init(void);
void led_on(void);
void wdg_feed(void);
void wdg_init(void);
void system_init(void);
extern uint8_t last_auth_sector;
extern uint32_t crypto_on;

uint8_t rfid_card_find(void);
uint8_t rfid_card_auth(uint8_t block, uint8_t *key, uint8_t *uid);
uint8_t rfid_card_read(uint8_t block, uint8_t *buf);
uint8_t rfid_block_read(uint8_t *uid, uint8_t *key, uint8_t block, uint8_t *buf);
uint8_t rfid_init_info_read(uint8_t mode);
uint8_t rfid_info_read(uint8_t mode, uint8_t tries);
void rfid_derive_key(uint8_t *uid, uint8_t *key);
void rfid_block_decrypt(uint8_t *in, uint8_t *out);
void rfid_info_print(void);
void rfid_poll(void);
void cmd_get_rfid(void);
uint8_t rx_head_check(uint8_t *head);
void rx_ring_push(uint8_t ch);
void rx_head_filter(uint8_t ch);
void rx_head_reset(void);
void reply_send(uint8_t cmd, uint8_t state, uint8_t *data, uint8_t len);
void reply_frame(uint8_t addr, uint8_t cmd, uint8_t state, uint8_t *data, uint8_t len);
uint8_t crc8(uint8_t *data, uint32_t len);
void rot_word(uint8_t *word);
uint32_t rx_ring_pop(uint8_t *buf, uint32_t max);
uint8_t frame_check(frame_t frame);
void cmd_dispatch(frame_t frame);
void delay_tick(void);
void usart_init(void);
void beep_gpio_init(void);
void beep_init(void);
void beep_off(void);
void beep_timer_init(void);
void chip_id_read(void);
void extra_init(void);
extern uint32_t chip_id[3];
void add_round_key(uint8_t *state, uint8_t *round_key);
uint8_t gf_mul2(uint8_t x);
void xor_bytes(uint8_t *dst, uint8_t *src, uint8_t n);
extern uint8_t round_keys[176];
void key_expansion(uint8_t *key);
void mix_columns(uint8_t *state, uint8_t inverse);
void shift_rows(uint8_t *state, uint8_t inverse);
void sub_word(uint8_t *word);
/* 4 rows of 12 bytes; a build gets it from the stock image (gen_tag_keys.py), the repo has none. */
extern const uint8_t key_table[4][12];
void get_key_a(uint8_t *key);
void get_key_b(uint8_t *key);
void sub_bytes(uint8_t *state, uint8_t inverse);
void aes_decrypt(uint8_t *state, uint8_t *key);
void aes_encrypt(uint8_t *state, uint8_t *key);
void rfid_derive_block(uint8_t *uid, uint8_t *block, uint8_t *key);
void timer5_init(void);

#endif
