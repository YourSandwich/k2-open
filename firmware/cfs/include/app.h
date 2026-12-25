/* CFS box main board (cfs0_000_153) app: its RAM objects and functions as the image uses them
 * (notes/boards/cfs0_153.md, notes/cfs_feed.decode.md). Names are ours unless
 * firmware/cfs/functions.tsv says otherwise; a field named at_XX is one no decode has explained. GPLv3. */
#ifndef CFS0_APP_H
#define CFS0_APP_H

#include <stddef.h>
#include <stdint.h>

#include "fm15_tag.h"

/* RT-Thread's struct rt_timer of this build: handed to rt_timer_* alone. */
struct timer {
    uint32_t at_00[11];
};

struct debounce {
    uint8_t value;
    uint8_t limit;
    uint8_t count;
};

/* A tag's text, as the engine keeps it per slot and the host gets it. */
struct tag_text {
    char month[1];
    char day[2];
    char year[2];
    char supplier[4];
    char batch[2];
    char material[6];
    char color[7];
    char length[4];
    char number[6];
    char reserve[6];
};

/* What the CFS writes behind a tag's text: the filament still on the spool. */
struct tag_high {
    float length;
    uint8_t valid;
    uint8_t at_05[3];
};

/* The preload engine, one slot at a time: the filament and hub inputs debounced, the slots waiting, and per slot the
 * tag's text and how full the spool is; passes counts the tag's turns past the reader. */
enum { STATE_START, STATE_IDLE, STATE_CHECK_HUB, STATE_PRETENSION, STATE_READ_RFID, STATE_HALTED };
#define SLOT_NONE 0xff
#define PERCENT_UNKNOWN 0xff

struct engine {
    uint8_t state;
    uint8_t slot;
    uint8_t material[4];
    struct debounce material_debounce[4];
    struct debounce hub_debounce[4];
    uint8_t at_1e[2];
    struct timer timer;
    uint8_t insert_queue[4];
    uint8_t passes;
    uint8_t at_51[7];
    uint8_t percent[4];
    struct tag_text tag[4];
    struct tag_high high[4];
};

struct control {
    uint8_t report;
    uint8_t mode;
    uint8_t saved_mode;
    uint8_t forced_slot;
    uint8_t inserted[4];
    uint8_t action[4];
    uint8_t forced[4];
};

/* error: the code the status reply carries in state 4; testing keeps the display from showing the climate. */
struct box {
    uint8_t humidity;
    int8_t temperature;
    uint8_t state;
    uint8_t error;
    uint8_t led_mode;
    uint8_t connected;
    uint8_t testing;
    uint8_t test_mode;
    uint8_t tighten;
};

/* What the LED thread shows; led_set clears showing, which ends the pattern that runs. */
struct led_req {
    volatile uint8_t showing;
    uint8_t at_01;
    uint8_t mode;
    uint8_t arg;
};

/* What the motors did last, by the names motor_info_print gives; blocked has a bit per feeder, then the hub's. */
struct motor_info {
    uint8_t blocked;
    uint8_t at_01[3];
    int8_t slot;
    uint8_t at_05[3];
    float feeder_voltage;
    float feeder_voltage_max;
    float feeder_thrust_voltage;
    float feeder_resistance_voltage;
    uint8_t feeder_target_speed;
    uint8_t at_19;
    int16_t feeder_pid_output;
    uint8_t feeder_dir;
    uint8_t at_1d[3];
    float hub_target_speed;
    float hub_curr_speed;
    uint8_t hub_pid_output;
    uint8_t hub_dir;
};

struct pid {
    float out;
    float min;
    float max;
    float err;
    float err1;
    float err2;
    float kp;
    float ki;
    float kd;
};

#define HUB_OUTPUTS_KEPT 56

/* RT-Thread's struct rt_ringbuffer. */
struct ring {
    uint32_t at_00[3];
};

/* The hub motor: outputs keeps the last PID outputs while load_watch is set, full_outputs of them at the limit. */
struct hub {
    struct timer timer;
    float rps;
    uint32_t fg_count;
    uint32_t fg_last;
    uint32_t slow_grace;
    uint8_t stall_count;
    uint8_t outputs_pool[HUB_OUTPUTS_KEPT];
    uint8_t at_75[3];
    struct ring outputs;
    uint32_t at_84;
    uint32_t full_outputs;
    uint8_t load_rounds;
    uint8_t overloaded;
    uint8_t load_watch;
    uint8_t at_8f;
    struct pid pid;
    void *pwm;
    uint8_t dir;
    uint8_t at_b9;
    uint16_t speed;
    uint16_t speed_before;
    int16_t trim;
};

struct mem_dev {
    uint32_t base;
    uint16_t pages;
};

struct mem_part {
    const struct mem_dev *dev;
};

struct list_node {
    struct list_node *next;
    struct list_node *prev;
    void *data;
};

struct list_head {
    struct list_node *next;
    struct list_node *prev;
};

/* A store the settings database can lie in, found by its name in g_list. */
struct store {
    const char *name;
    uint32_t size;
    const struct mem_part *part;
    void (*erase)(const struct mem_part *part, uint32_t offset, uint32_t size);
    void (*read)(const struct mem_part *part, uint32_t offset, uint8_t *out, uint32_t len);
    void (*write)(const struct mem_part *part, uint32_t offset, const uint8_t *data, uint32_t len);
};

/* One value of the settings database, and the table of a store's values: the first is the header, the checksum over
 * the rest and its length; data is the store's image of size bytes in RAM. */
struct db_value {
    void *value;
    uint32_t size;
};

struct db_header {
    uint32_t crc;
    uint32_t size;
};

struct db_table {
    const struct db_value *values;
    uint32_t count;
    uint8_t *data;
    uint32_t size;
};

struct database {
    const struct db_table *tables;
    uint32_t count;
};

struct detooth {
    uint8_t armed;
    uint8_t at_01;
    uint8_t at_02;
};

struct cmd_flags {
    uint8_t frame;
    uint8_t at_01;
    uint8_t reply_off;
    uint8_t at_03;
    uint8_t motor_block;
    uint8_t at_05;
    uint8_t at_06;
    uint8_t at_07;
    uint8_t at_08;
};


#define AUTO_ADDR_ENTRIES 4
struct auto_addr_entry {
    const char *name;
    uint32_t id;
    void (*handler)(const struct auto_addr_entry *cmd, uint8_t *addr);
    uint8_t *data;
    int32_t size;
    uint32_t sent;
    int32_t repeat;
    uint32_t delayed;
    uint32_t delay_min;
    uint32_t delay_max;
    uint32_t state;
    uint32_t start_tick;
    uint32_t delay;
};

/* pins: the encoder's clock, data out and data in. */
struct wheel {
    uint8_t monitor;
    uint8_t started;
    uint8_t shell_ready;
    uint8_t pins[3];
    uint8_t at_06[2];
    float shown;
    uint32_t polls;
    uint8_t reply[4];
    float value;
};

struct encoder;

struct encoder_bus {
    void (*init)(void);
    int (*transfer)(const uint8_t *out, uint8_t *in, uint32_t len, uint32_t timeout_ms);
};

struct encoder {
    const struct encoder_bus *bus;
    int32_t bits;
    int32_t full;
    int32_t dir;
    uint16_t single;
    uint16_t simulated;
    float sim_step;
    float sim_position;
    int32_t count;
    int32_t raw;
    int32_t pos;
    int32_t prev;
    int32_t total;
    int32_t turns;
    int32_t zero;
    uint32_t at_38;
    uint8_t *reply;
    void (*init)(struct encoder *e);
    uint8_t (*setup)(struct encoder *e, const struct encoder_bus *bus, uint8_t *reply);
    int32_t (*unwrap)(struct encoder *e);
    int32_t (*step)(struct encoder *e);
    int32_t (*read_count)(struct encoder *e);
    void (*read)(struct encoder *e);
    int32_t (*angle)(struct encoder *e);
    uint8_t (*cmd_31)(const struct encoder *e);
    uint8_t (*reg_write)(const struct encoder *e, uint16_t reg, const uint8_t *data, uint32_t len);
    uint8_t (*reg_read)(const struct encoder *e, uint16_t reg, uint8_t *data, uint32_t len);
    uint8_t (*cmd_c0)(const struct encoder *e);
};

struct buf {
    const char *name;
    uint8_t *base;
    uint16_t size;
    uint16_t rd;
    uint16_t wr;
    uint8_t flags;
};

union conv16 {
    uint16_t h;
    uint8_t b[2];
};

union conv32 {
    float f;
    uint8_t b[4];
};

/* What the tag manager keeps of a slot's spool (rfid_mgr_fila_*): used_inc still has to go onto the tag, pos the wheel's
 * millimetres it last counted from, unread the times no tag came by, due that the tag wants an update. */
enum { FILA_IDLE, FILA_PRINT, FILA_BACK };

struct fila {
    uint32_t used_inc;
    uint32_t total_mm;
    uint32_t back_tick;
    float pos;
    uint32_t unread;
    uint8_t percent;
    uint8_t due;
    uint8_t state;
    uint8_t known;
    struct fm15_tag tag;
};

#define FEEDER_VOLTS_KEPT 5

/* A slot's AT8236 driver: two pins, or with use_pwm set two PWM channels. The motor's current reads as a voltage; the
 * PID holds it between lower and upper, set around the voltage of the start. */
struct feeder {
    uint8_t use_pwm;
    uint8_t at_01[3];
    union {
        void *pwm;
        uint8_t pins[2];
    } out;
    const char *pwm_name;
    uint16_t pwm_channel;
    uint8_t at_0e[2];
    void *pwm_2;
    const char *pwm_2_name;
    uint16_t pwm_2_channel;
    uint8_t at_1a[2];
    void *adc;
    const char *adc_name;
    int8_t adc_channel;
    uint8_t at_25[3];
    struct timer timer;
    float volts[FEEDER_VOLTS_KEPT];
    uint8_t volts_next;
    int8_t rounds;
    uint8_t at_6a[2];
    void (*trim)(int32_t);
    float start_volts;
    float upper;
    float lower;
    uint8_t limit;
    uint8_t loaded;
    uint8_t started;
    uint8_t at_7f;
    struct pid pid;
    uint8_t steady;
    uint8_t at_a5[3];
    uint16_t speed;
    uint16_t dir;
};

/* The two gain sets of a feeder's PID, by the names at8236_pid_set gives. */
struct feeder_gains {
    float bkp;
    float bki;
    float bkd;
    float outkp;
    float outki;
    float outkd;
};

/* The slot a command names, the one before, and the one that feeds, for the lights and the follower; to_uart sends the tests' prints to the serial
 * port too, at the host's word (command 0x51) or a test's own. */
struct slot_sel {
    uint8_t index;
    uint8_t at_01;
    uint8_t fed;
    uint8_t to_uart;
};

/* The aging tests' place (aging.c), on the display: the slot, the step of its round and the round, whose hundreds light
 * the marks; an error of 1 to 3 names the blocked motors (bit_pair). */
struct aging {
    uint8_t failed_step;
    uint8_t step;
    uint8_t error;
    uint8_t slot;
    uint8_t next_slot;
    uint8_t round;
    uint8_t hundreds;
};

#define DEVICE_UID ((const volatile uint32_t *)0x1ffff7e8u)

_Static_assert(offsetof(struct engine, insert_queue) == 0x4c && offsetof(struct engine, percent) == 0x58 &&
                   offsetof(struct engine, high) == 0xfc,
               "struct engine follows the image's offsets");
_Static_assert(offsetof(struct box, tighten) == 8, "struct box follows the image's offsets");
_Static_assert(sizeof(struct pid) == 36 && sizeof(struct auto_addr_entry) == 0x34 && sizeof(struct list_head) == 8,
               "the image's sizes");
_Static_assert(offsetof(struct auto_addr_entry, handler) == 0x08 && offsetof(struct auto_addr_entry, sent) == 0x14 &&
                   offsetof(struct auto_addr_entry, repeat) == 0x18 &&
                   offsetof(struct auto_addr_entry, state) == 0x28 && offsetof(struct auto_addr_entry, delay) == 0x30,
               "the image's offsets");
_Static_assert(offsetof(struct encoder, raw) == 32 && offsetof(struct encoder, turns) == 48 &&
                   offsetof(struct encoder, init) == 64 && sizeof(struct encoder) == 0x6c &&
                   offsetof(struct buf, flags) == 14 && offsetof(struct wheel, value) == 0x14,
               "the image's offsets");
_Static_assert(sizeof(struct fm15_tag) == 0x4c && sizeof(struct fila) == 0x64 && sizeof(struct tag_text) == 0x28 && sizeof(struct feeder) == 0xac &&
                   offsetof(struct feeder, adc_name) == 0x20 && offsetof(struct feeder, trim) == 0x6c &&
                   offsetof(struct feeder, pid) == 0x80 && offsetof(struct feeder, steady) == 0xa4,
               "the image's sizes and offsets");
_Static_assert(offsetof(struct hub, stall_count) == 0x3c && offsetof(struct hub, overloaded) == 0x8d &&
                   sizeof(struct hub) == 0xc0 && offsetof(struct box, led_mode) == 4,
               "the image's offsets");
_Static_assert(sizeof(struct motor_info) == 0x2c && offsetof(struct motor_info, hub_pid_output) == 0x28,
               "the image's offsets");

extern uint8_t g_secure_chip;
extern struct detooth g_detooth;
extern struct control g_control;
extern struct box g_box;
extern struct cmd_flags g_cmd_flags;
extern struct engine g_engine;
extern struct auto_addr_entry g_auto_addr[4];
extern uint8_t g_payload_20004364[0x20];
extern uint8_t g_payload_20004384[0x20];
extern const uint16_t lcd_glyphs[36];
extern struct wheel g_wheel;
extern uint8_t g_rfid_rec[2][2][16];
extern uint8_t g_table_200001ec[4];
extern union conv16 g_conv16;
extern union conv32 g_conv32;
extern struct fm15_tag g_rfid_readers[4];
extern struct fila g_fila[4];
extern struct slot_sel g_slot_sel;
extern struct feeder g_feeder[4];
extern struct motor_info g_motor_info;
extern struct led_req g_led;
extern struct hub g_hub;
extern struct list_head g_list;
extern struct aging g_aging;

uint8_t secure_chip_get(void);
void cmd_flags_init(void);
void detooth_at_01_clear(void *parameter);
uint8_t cycle4_next(uint8_t index);
void reverse_detooth_disarm(void);
uint8_t detooth_at_02_is_1(void);
uint8_t engine_busy(void);
void preload_mode_run(void);
void engine_halt(void);
void engine_reset(void);
uint8_t engine_in_pretension(void);
uint8_t box_idle_untightened(void);
uint8_t engine_material(uint8_t slot);
void engine_percent_set(uint8_t slot, uint8_t percent);
void engine_tag_high_set(uint8_t slot, const struct tag_high *high);
void insert_queue_remove(uint8_t slot);
uint8_t slot_actions_take(uint8_t *out, uint8_t *bits);
void pid_init(struct pid *pid);
void pid_reset(struct pid *pid);
void pid_limits_set(struct pid *pid, float min, float max);
void pid_gains_set(struct pid *pid, float kp, float ki, float kd);
void pid_gains_get(const struct pid *pid, float *kp, float *ki, float *kd);
float pid_step(struct pid *pid, float target, float actual);
void debounce_init(struct debounce *d, uint8_t value, uint8_t limit);
uint8_t debounce_step(struct debounce *d, uint8_t value);
uint32_t low6_shift2(uint32_t x);
uint16_t lcd_digit_glyph(uint8_t digit);
uint8_t lcd_const_16(void);
uint16_t lcd_letter_glyph(uint8_t c);
uint8_t auto_addr_has(uint32_t id);
uint8_t auto_addr_const_6(void);
int auto_addr_byte2_plus_3(const uint8_t *frame);
void device_uid_get(uint32_t *uid);
uint16_t eeprom_size(void);
float wheel_mm(void);
int32_t encoder_angle(struct encoder *e);
int32_t encoder_unwrap(struct encoder *e);
void encoder_init(struct encoder *e);
uint8_t encoder_setup(struct encoder *e, const struct encoder_bus *bus, uint8_t *reply);
void buf_init(const char *name, struct buf *b, uint8_t *base, uint16_t size);
void buf_reset(struct buf *b);
int buf_space(const struct buf *b);
int buf_used(const struct buf *b);
uint8_t *buf_read_ptr(const struct buf *b);
uint8_t rfid_record_unready(uint8_t reader, uint8_t antenna);
uint8_t table_200001ec_init(void);
void float_from_bytes(const uint8_t *src, float *out);
void u16_to_bytes(uint8_t *dst, uint16_t value);
void u16_from_bytes(const uint8_t *src, uint16_t *out);
uint8_t rfid_readers_init(void);
uint8_t fila_value(uint8_t slot);
uint8_t fila_unread(uint8_t slot);
uint8_t fila_clear(uint8_t slot);
uint8_t fila_first_ready(void);
uint8_t crc8(const uint8_t *data, uint32_t len);
uint8_t slot_mask_index(uint32_t mask, uint8_t *index, uint8_t no_all);
uint8_t prints_to_uart(void);
void feeder_trim_cb_set(uint8_t i, void (*trim)(int32_t));
uint8_t feeder_steady(uint8_t i);
uint8_t feeder_dir(int8_t i);
uint8_t feeder_speed(int8_t i);
float feeder_voltage_now(void);
float feeder_voltage_max(void);
void feeder_voltages_clear(void);
void led_set(uint8_t mode, uint8_t arg);
void hub_fg_isr(void *args);
uint8_t hub_stalled(void);
void hub_load_watch(uint8_t value);
uint8_t hub_overloaded(void);
uint8_t hub_dir(void);
uint8_t hub_speed(void);
uint8_t hub_speed_before(void);
int32_t hub_rps_abs(void);
void word_store(uint32_t *p, uint32_t value);
void flash_read(const struct mem_part *part, uint32_t offset, uint8_t *dst, uint32_t len);
void list_append(struct list_node *node, void *data);
void list_del(struct list_node *node);
void node_erase(const struct list_node *node, uint32_t offset, uint32_t size);
void node_erase_all(const struct list_node *node);
void node_read(const struct list_node *node, uint32_t offset, uint8_t *out, uint32_t len);
uint8_t database_crc_check(const struct db_table *table, uint32_t *out);
int32_t db_key_split(uint32_t v, uint32_t *out);
void aging_init(void);
uint8_t bit_pair(uint32_t n, uint32_t bits);
uint8_t aging_over_4(uint8_t mode, float value);
uint8_t aging_over_5(uint8_t mode, float value);

#endif
