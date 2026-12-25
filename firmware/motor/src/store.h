/* The parameter store of the motor app, sys->store at 0x20000b60 (our name; fields at stock's offsets, named by their
 * use in its constructor 0x6846 and its methods 0x9c46-0xb182). GPLv3. */
#ifndef STORE_H
#define STORE_H

#include <stdint.h>
#include "mcu.h"

typedef struct Store Store;

/* One registered parameter: its variable, the C type's name (the store switches on it) and the parameter's name. */
typedef struct {
    void *ptr;
    const char *type_name;
    const char *name;
    uint8_t size;
    uint8_t type;
    uint8_t unread_0e[0x10 - 0x0e];
} Param;

/* The header page 0x100 below the parameters: magic, the calibration and the board's uuid (sys copies it to id_1e), then
 * a byte sum over everything before the sum; hdr_ram is its RAM copy. */
typedef struct {
    uint16_t magic;
    uint16_t phase_order_invert;
    float elec_offset;
    float elec_offset_err_deg;
    uint8_t uuid[8];
    uint8_t unread_14[0x8e - 0x14];
    uint16_t sum;
} StoreHdr;

/* store_param_io's modes. */
enum {
    STORE_SAVE,
    STORE_LOAD,
    STORE_PRINT,
    STORE_SAVE_TEXT,
    STORE_PEEK,
    STORE_NONE,
    STORE_SET_TEXT,
    STORE_GET,
};

#define STORE_HDR_MAGIC 0x5a5a
#define STORE_SUM_ID 225

struct Store {
    Mcu *mcu;
    uint8_t unread_0004;
    uint8_t reboot_after_write;
    uint16_t u16_06;
    uint16_t flashmg_checksum_restore_en;
    uint16_t count;
    uint16_t max_id;
    uint16_t total;
    uint16_t flash_key;
    uint8_t unread_0012[0x18 - 0x12];
    uint16_t printing;
    uint16_t print_id;
    uint16_t print_off;
    uint16_t flash_checksum;
    uint16_t checksum;
    uint8_t unread_0022[0x24 - 0x22];
    uint32_t size;
    uint32_t base;
    uint32_t hdr;
    uint32_t end;
    StoreHdr hdr_ram;
    uint16_t flash_param_version;
    uint8_t unread_00c6[0xc8 - 0xc6];
    const char *date;
    Param param[256];
    void (*construct)(Store *self);
    void (*init)(Store *self);
    void (*reg)(Store *self, uint16_t id, uint8_t type, void *ptr, uint8_t size, const char *type_name,
                const char *name);
    uint8_t unread_10d8[0x10e0 - 0x10d8];
    void (*print_start)(Store *self);
    void (*print_step)(Store *self);
    void (*print_poll)(Store *self);
    uint8_t (*save_key)(Store *self, const char *key);
    uint8_t (*load_key)(Store *self, const char *key);
    uint8_t (*save_all)(Store *self);
    uint8_t (*load_all)(Store *self);
    uint8_t (*print_key)(Store *self, const char *key);
    uint8_t (*print_all)(Store *self);
    uint8_t (*peek_key)(Store *self, const char *key);
    uint8_t (*peek_all)(Store *self);
    uint8_t (*find)(Store *self, const char *key, uint16_t *id, uint32_t *off);
    uint8_t (*param_io)(Store *self, Param p, uint32_t off, uint8_t mode, void *arg);
    uint8_t (*verify)(Store *self);
    void (*erase_all)(Store *self);
    uint8_t (*write_all)(Store *self);
    uint8_t (*erase_key)(Store *self, const char *key);
    uint8_t (*write_key)(Store *self, const char *key);
    uint8_t (*get_key)(Store *self, const char *key);
    void (*set_text)(Store *self, uint8_t id, const char *text);
    StoreHdr *(*hdr_read)(Store *self, StoreHdr *dst);
    uint8_t (*hdr_check)(Store *self);
    uint8_t (*hdr_write)(Store *self, StoreHdr *src);
    void (*hdr_erase)(Store *self);
};

/* Set to 1 and to the header's address when the header page is erased; nothing in the image reads them. */
extern uint8_t store_erase_flag;
extern uint32_t store_erase_addr;
/* print_step's pacing counter (modulo 50). */
extern uint16_t store_tick;
/* The 4-byte value buffer: STORE_PEEK and STORE_GET leave halfwords in it, the get command reads it as a float, a word or
 * bytes. */
typedef union {
    float f;
    uint32_t u;
    uint16_t h[2];
    uint8_t b[4];
} StorePeek;
extern StorePeek store_peek;

void store_reg(Store *self, uint16_t id, uint8_t type, void *ptr, uint8_t size, const char *type_name,
               const char *name);
uint8_t store_save_key(Store *self, const char *key);
uint8_t store_load_key(Store *self, const char *key);
uint8_t store_save_all(Store *self);
uint8_t store_load_all(Store *self);
uint8_t store_print_key(Store *self, const char *key);
uint8_t store_peek_key(Store *self, const char *key);
void store_print_poll(Store *self);
void store_erase_all(Store *self);
uint8_t store_erase_key(Store *self, const char *key);
uint8_t store_write_key(Store *self, const char *key);
uint8_t store_get_key(Store *self, const char *key);
uint8_t store_hdr_check(Store *self);
void store_hdr_erase(Store *self);
uint8_t store_print_all(Store *self);
uint8_t store_peek_all(Store *self);
void store_print_start(Store *self);
uint8_t store_find(Store *self, const char *key, uint16_t *id, uint32_t *off);
uint8_t store_verify(Store *self);
uint8_t store_param_io(Store *self, Param p, uint32_t off, uint8_t mode, void *arg);
void store_set_text(Store *self, uint8_t id, const char *text);
uint8_t store_write_all(Store *self);
StoreHdr *store_hdr_read(Store *self, StoreHdr *dst);
uint8_t store_hdr_write(Store *self, StoreHdr *src);
void store_print_step(Store *self);
void store_init(Store *self);
void store_construct(Store *self);

#endif
