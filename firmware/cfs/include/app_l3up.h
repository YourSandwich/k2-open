/* CFS box main board (cfs0_000_153) app, level 3 and up: the functions firmware/cfs/functions_app_l3up.tsv lists and
 * what they call of RT-Thread and the C library. Names are ours; a field named at_XX is one no decode
 * has explained. GPLv3. */
#ifndef CFS0_APP_L3UP_H
#define CFS0_APP_L3UP_H

#include "app.h"
#include "init_flags.h"

#define CFS_SLOTS 4

/* g_box.state, by the names box_state_show prints. */
enum { BOX_IDLE, BOX_PRELOAD, BOX_PRINT, BOX_RELOAD, BOX_ERROR, BOX_TEST };

/* The detectors that fire when an input read alike so many times in a row; feeding and the tests have a set each. */
enum { TRIGGER_SLOT_HIGH, TRIGGER_SLOT_LOW, TRIGGER_HUB_HIGH, TRIGGER_HUB_LOW, TRIGGERS };

/* The speeds box_init sets and command 9 changes in part, 0 to 255: a feeder's and the hub's towards the nozzle and
 * back; hub_fetch brings filament to the hub, hub_feed on to the toolhead, hub_press into the extruder (stage 8). */
struct speeds {
    uint8_t at_00;
    uint8_t feeder_forward;
    uint8_t hub_forward;
    uint8_t hub_feed;
    uint8_t hub_press;
    uint8_t hub_fetch;
    uint8_t feeder_back;
    uint8_t hub_back;
};
/* reply_frame_build writes its crc at +0x69 of the frame. */
#define REPLY_FRAME_SIZE 0x6a

/* The box's address on the bus and the speeds of its motors, one after the other, and the pointers stock takes both
 * through. */
extern uint8_t g_box_addr;
extern struct speeds g_speeds;
extern uint8_t *g_rs485_addr;
extern const char *g_rs485_name;
extern void *g_rs485_device;
extern const uint32_t lcd_check_word;

/* The two RFID readers' software I2C pins, stock's pool word 0x0800bfc4 naming the table. */
struct rfid_i2c_pins {
    uint16_t scl;
    uint16_t sda;
};

extern struct rfid_i2c_pins g_rfid_pins[2];

/* The Arm run-time ABI copy and set (IHI 0043) that stock calls where C would call memcpy and memset. */
void __aeabi_memcpy(void *dest, const void *src, size_t n);
void __aeabi_memset(void *dest, size_t n, int c);
void __aeabi_memcpy4(void *dest, const void *src, size_t n);
void __aeabi_memclr(void *dest, size_t n);
int memcmp(const void *a, const void *b, size_t n);
/* RT-Thread's own calls (rtthread.h), its rt_err_t, rt_tick_t and rt_int32_t written as their 32-bit types. */
int32_t rt_thread_mdelay(int32_t ms);
int rt_kprintf(const char *fmt, ...);
uint32_t rt_tick_get(void);
uint32_t rt_tick_from_millisecond(int32_t ms);
uint32_t rt_hw_interrupt_disable(void);
void rt_hw_interrupt_enable(uint32_t level);
void rt_hw_cpu_reset(void);
char *rt_strncpy(char *dst, const char *src, uint32_t n);
void *malloc(uint32_t size);
void free(void *p);
uint32_t rt_device_write(void *dev, int32_t pos, const void *buf, uint32_t size);
void *rt_device_find(const char *name);
int32_t rt_device_init(void *dev);
int32_t rt_device_open(void *dev, uint16_t oflag);
uint8_t rt_object_get_type(void *object);
void rt_timer_init(void *timer, const char *name, void (*timeout)(void *parameter), void *parameter, uint32_t time,
                   uint8_t flag);
int32_t rt_timer_detach(void *timer);
void *rt_timer_create(const char *name, void (*timeout)(void *parameter), void *parameter, uint32_t time, uint8_t flag);
void rt_enter_critical(void);
/* RT-Thread's rt_i2c_msg. */
struct i2c_msg {
    uint16_t addr;
    uint16_t flags;
    uint16_t len;
    uint8_t *buf;
};
uint32_t rt_i2c_transfer(void *bus, struct i2c_msg *msgs, uint32_t num);
void rt_exit_critical(void);
int32_t rt_timer_start(void *timer);
int32_t rt_timer_stop(void *timer);
int32_t rt_adc_enable(void *device, uint32_t channel);
uint32_t rt_adc_read(void *device, uint32_t channel);
int32_t rt_adc_disable(void *device, uint32_t channel);
int32_t rt_pwm_set(void *device, int channel, uint32_t period, uint32_t pulse);
int32_t rt_pwm_enable(void *device, int channel);
void rt_ringbuffer_init(struct ring *ring, uint8_t *pool, int32_t size);
void rt_ringbuffer_reset(struct ring *ring);
uint32_t rt_ringbuffer_data_len(struct ring *ring);
uint32_t rt_ringbuffer_putchar(struct ring *ring, uint8_t byte);
uint32_t rt_ringbuffer_getchar(struct ring *ring, uint8_t *byte);
int32_t rt_thread_init(void *thread, const char *name, void (*entry)(void *parameter), void *parameter,
                       void *stack_start, uint32_t stack_size, uint8_t priority, uint32_t tick);
int32_t rt_thread_startup(void *thread);
void __aeabi_memclr4(void *dest, size_t n);
void rt_pin_mode(int32_t pin, uint8_t mode);
void rt_pin_write(int32_t pin, uint8_t value);
int rt_pin_read(int32_t pin);
int32_t rt_pin_irq_enable(int32_t pin, uint8_t enabled);
int32_t rt_pin_attach_irq(int32_t pin, uint8_t mode, void (*handler)(void *args), void *args);
void rt_hw_us_delay(uint32_t us);
void rcu_periph_clock_enable(uint32_t periph);
int atoi(const char *s);
long atol(const char *s);
int strcmp(const char *a, const char *b);
int printf(const char *format, ...);

struct buffer_state {
    uint8_t free;
    uint8_t at_01;
    uint16_t free_count;
};

extern struct buffer_state g_buffer_state;
/* The buffer waits' targets, stock's 02 01 (cfs_feed.decode.md, "2. Feed inputs"): index 0 waits for status 2.
 * buffer_wait reads it at an unchecked index, stock's reach (notes/issues/cfs_firmware.md, the three such reads). */
extern uint8_t g_buffer_targets[2];
extern uint8_t g_byte_20000524;
extern struct speeds *g_speed_params;

/* The ten input pins (cfs_feed.decode.md, "2. Feed inputs"): the slots' material sensors, from INPUT_HUB_FIRST their
 * hub sensors, then the buffer limits, which stock also names by their pin numbers. */
#define INPUT_PINS 10
#define INPUT_HUB_FIRST 4
#define BUF_LIMIT_1_PIN 56
#define BUF_LIMIT_2_PIN 57
extern int32_t g_input_pins[INPUT_PINS];

/* A slot's two LED lines, in the table g_led's row names as the led thread's pool base. */
struct led_pins {
    int32_t blue;
    int32_t red;
};
extern struct led_pins g_led_pins[CFS_SLOTS];

/* What the board tests keep: the climate the host measured, the counts their detectors last ran with, where the wheel
 * stood when filament_back_until_still ended, and the buffer test's tally: a switch that missed its turn is an error. */
struct test_state {
    int8_t host_temp;
    uint8_t host_hum;
    uint16_t trigger_last[TRIGGERS];
    uint8_t at_0a[2];
    float pos;
    int32_t buffer_free;
    int32_t buffer_full;
    int32_t full_missed;
    int32_t empty_missed;
};

struct mode_switch {
    uint8_t held;
    uint8_t page;
    uint8_t at_02[2];
    uint32_t last_tick;
    uint32_t page_tick;
};

/* The per-channel test: where each slot's filament stands before a reader, and the tally in the order its table prints
 * it (ch, count, pass, fail). */
enum { CH_STUCK = 3, CH_READY, CH_MOVED_ASIDE };
struct ch_test {
    uint8_t place[CFS_SLOTS];
    uint32_t count[CFS_SLOTS];
    uint32_t pass[CFS_SLOTS];
    uint32_t fail[CFS_SLOTS];
    uint8_t all_ok;
};

_Static_assert(offsetof(struct ch_test, all_ok) == 52, "struct ch_test follows the image");
_Static_assert(offsetof(struct test_state, pos) == 12 && sizeof(struct test_state) == 0x20,
               "struct test_state follows the image");

extern struct test_state g_test_state;

/* The six threads main starts, each an rt_thread of this build, and their stacks (cfs0_153.md section 4). */
struct thread {
    uint32_t at_00[0x23];
};
extern struct thread g_heartbeat_thread;
extern struct thread g_preload_thread;
extern struct thread g_rs485_thread;
extern struct thread g_lcd_thread;
extern struct thread g_led_thread;
extern struct thread g_print_check_thread;
extern uint32_t g_heartbeat_stack[0x200 / 4];
extern uint32_t g_preload_stack[0x1000 / 4];
extern uint32_t g_rs485_stack[0xc00 / 4];
extern uint32_t g_lcd_stack[0x400 / 4];
extern uint32_t g_led_stack[0x200 / 4];
extern uint32_t g_print_check_stack[0x400 / 4];
void heartbeat_thread(void *parameter);
void preload_thread(void *parameter);
void rs485_thread(void *parameter);
void lcd_thread(void *parameter);
void led_thread(void *parameter);
void print_check_thread(void *parameter);

#define SERIAL_BYTES 19
/* The box's serial number, EEPROM 0x000. */
extern char g_serial[SERIAL_BYTES];
extern uint32_t g_test_trigger_counts[TRIGGERS][CFS_SLOTS];
extern uint32_t g_aging_trigger_counts[TRIGGERS][CFS_SLOTS];
extern uint16_t g_aging_trigger_last[TRIGGERS];
extern struct mode_switch g_mode_switch;
extern struct speeds *g_feed_speeds;
extern uint32_t g_db_key5;

/* The settings page (0x0807f800) and its image in RAM: the header, key 5 (the version) and key 6 (the mode). */
#define SETTINGS_FLASH 0x0807f800u
#define DB_TABLES 1
struct db_image {
    struct db_header header;
    uint32_t version;
    uint8_t mode;
};
struct database_state {
    const struct database *db;
    struct list_node *nodes[DB_TABLES];
};
/* The settings page's store: its part and its node in g_list, one after the other as stock's code reaches both. */
struct flash_state {
    struct mem_part part;
    struct list_node node;
};
extern const struct mem_dev gd32_flash;
extern const struct store gd32_flash_store;
extern struct flash_state g_flash;
#define DB_VALUES 3
extern const struct db_value db_values[DB_VALUES];
extern const struct db_table db_tables[DB_TABLES];
extern const struct database database;
extern struct db_image g_db_image;
extern const char *g_database_stores[DB_TABLES];
extern struct database_state g_database;
void flash_word_write(uint32_t address, uint32_t word);
void flash_erase(const struct mem_part *part, uint32_t offset, uint32_t size);
void flash_write(const struct mem_part *part, uint32_t offset, const uint8_t *data, uint32_t len);
int flash_init(void);
struct list_node *flash_node_find(const char *name);
void node_write(const struct list_node *node, uint32_t offset, const uint8_t *data, uint32_t len);

/* The AHT10's state: a non-zero fixed takes temp_set and hum_set as the reading; ready once a reading went through. */
struct aht10 {
    uint8_t fixed;
    uint8_t at_01[3];
    void *bus;
    uint32_t ready;
    int32_t temp_set;
    int32_t hum_set;
};
_Static_assert(offsetof(struct aht10, ready) == 8 && sizeof(struct aht10) == 0x14, "struct aht10 follows the image");

extern struct aht10 g_aht10;
extern struct speeds *g_stage_speeds;
extern uint8_t *g_lcd_addr;
extern uint32_t g_word_200001cc;
extern uint32_t g_words_2000001c[2];
extern uint32_t g_chip_uid[3];

uint8_t frame_crc(const uint8_t *frame);
void reply_frame_build(uint8_t *frame, uint8_t addr, uint8_t cmd, const uint8_t *data, int len);
void rs485_open(void);
int rs485_init(void);
int reset_command(void);
int command_length_wrong(uint8_t cmd, uint8_t len, uint8_t want);
void uid_report(void);
void echo_next(uint8_t v);
void speed_command(const uint8_t *frame);
void led_command(uint8_t mode);
void buffer_report(void);
void frame_write(void *dev, const uint8_t *frame);
void reply_frame_send(uint8_t cmd, uint8_t sub, const uint8_t *data, int len);
int frame_crc_ok(const uint8_t *frame);
void lcd_pins_init(void);
void lcd_bits_msb(uint8_t bits, uint8_t n);
void lcd_bits_lsb(uint16_t bits, uint8_t n);
void lcd_command(uint8_t command);
uint8_t lcd_byte_read(void);
void lcd_init(void);
int lcd_start(void);
void lcd_shell(int argc, char **argv);
void lcd_ram_write(uint8_t addr, const uint16_t *data, uint8_t n);
void lcd_ram_read(uint8_t addr, uint8_t *data, uint8_t n);
const struct tag_text *engine_tag_text(uint8_t slot);
uint8_t engine_percent_get(uint8_t slot);
int slot_level_wait(uint8_t slot, int level);
int hub_level_wait(uint8_t slot, int level);
uint8_t hub_pin_low(uint8_t slot);
uint8_t hub_pin_low_50ms(uint8_t slot);
int buffer_status(void);
void rfid_i2c_start(uint8_t reader);
void rfid_i2c_write_byte(uint8_t reader, uint8_t byte, uint8_t *nack);
void rfid_i2c_stop(uint8_t reader);
void rfid_i2c_read_byte(uint8_t reader, uint8_t *out, int more);
void rfid_sda_out(uint8_t reader);
void rfid_sda_in(uint8_t reader);
void led_idle_show(void);
void led_line_all(uint8_t led, uint8_t on);
void eeprom_i2c_stop(void);
void eeprom_i2c_start(void);
void eeprom_i2c_write_byte(uint8_t byte);
int eeprom_i2c_ack_wait(void);
void eeprom_i2c_ack(void);
void eeprom_i2c_nack(void);
void wheel_zero(void);
int wheel_step_read(void);
int wheel_id_check(void);
int odo_mag(int argc, char **argv);
int test_hub_low_trigger(uint8_t ch, uint8_t mode, uint16_t count);
int test_hub_high_trigger(uint8_t ch, uint8_t mode, uint16_t count);
int test_slot_high_trigger(uint8_t ch, uint8_t mode, uint16_t count);
int test_slot_low_trigger(uint8_t ch, uint8_t mode, uint16_t count);
int slot_high_trigger(uint8_t ch, uint8_t mode, uint16_t count);
int slot_low_trigger(uint8_t ch, uint8_t mode, uint16_t count);
int hub_high_trigger(uint8_t ch, uint8_t mode, uint16_t count);
int hub_low_trigger(uint8_t ch, uint8_t mode, uint16_t count);
int database_load(int table);
const void *database_get_value(int key);
void database_set_value(int key, const void *data, uint32_t len);
void database_save(void);
void output_b0_set(uint8_t on);
uint8_t slot_has_filament(uint8_t slot);
void slot_inserted(uint8_t slot);
void slot_pulled_out(uint8_t slot);
void slot_led_line(uint8_t slot, uint8_t red, uint8_t on);
int input_read(uint8_t line);
void led_lines_off(void);
int buffer_wait(uint8_t index, uint32_t ms);
int aht10_init(void);
int aht10_read(float *temp, float *hum);
/* led_set's modes; the last three stand still, and the thread then runs on without a pause, as it does for a mode it
 * does not know (notes/issues/cfs_firmware.md). */
enum {
    LED_CHASE_RED,
    LED_CHASE_BLUE,
    LED_INPUTS,
    LED_PULSE_BLUE,
    LED_BLINK_RED,
    LED_STEADY_RED,
    LED_FLASH_RED,
    LED_PULSE_RED,
    LED_PULSE_ALL_RED,
    LED_SWAP,
    LED_BUFFER,
    LED_OFF,
    LED_ALL_BLUE,
    LED_ALL_RED
};

void slot_led_set(uint8_t slot, uint8_t error);
void led_slot_inputs_show(uint8_t slot);
void led_pins_init(void);
int led_init(void);
void led_chase(uint8_t red, int32_t ms);
void led_pulse(uint8_t slot, uint8_t red, uint8_t rounds);
void led_pulse_all(uint8_t red, uint8_t rounds);
int led_test(int argc, char **argv);
const struct tag_high *engine_tag_high(uint8_t slot);
int preloading_shell(int argc, char **argv);

/* The board test (board_test.c, io_test.c): 1 for each part that passed, reported by g_board_test_names in this order. */
#define BOARD_TESTS 24
#define BOARD_READERS 2
struct board_test {
    uint8_t eeprom;
    uint8_t hub;
    uint8_t bdc[CFS_SLOTS];
    uint8_t gpio[14];
    uint8_t climate;
    uint8_t wheel;
    uint8_t rfid[BOARD_READERS];
};
_Static_assert(sizeof(struct board_test) == BOARD_TESTS, "struct board_test follows the image");
extern struct board_test g_board_test;
extern const char *g_board_test_names[BOARD_TESTS];
int sprintf(char *out, const char *format, ...);
int rt_sprintf(char *out, const char *format, ...);

/* To the console, and to the serial port too: always, or only while the bus is set to it. */
#define PRINT_BOTH(...)                                                                                                \
    do {                                                                                                               \
        rt_kprintf(__VA_ARGS__);                                                                                       \
        printf(__VA_ARGS__);                                                                                           \
    } while (0)
#define PRINT_AS_SET(...)                                                                                              \
    do {                                                                                                               \
        int to_uart = prints_to_uart();                                                                            \
        rt_kprintf(__VA_ARGS__);                                                                                       \
        if (to_uart)                                                                                                   \
            printf(__VA_ARGS__);                                                                                       \
    } while (0)
void gpio_result_print(uint8_t err);
uint8_t gpio_pair_check(uint8_t in, uint8_t out);
uint8_t gpio_pair_check_both(uint8_t a, uint8_t b);
uint8_t gpio_pair_check_pullup(uint8_t in, uint8_t out);
void gpio_test(void);
void bdc_detect(void);
uint8_t board_rfid_check(uint8_t reader);
void board_test_report(void);
void main_pcb_test_mode(void);
int test_tag_read(uint8_t reader);
void rfid_test_run(int rounds);
void hub_watch_thread(void);
void hub_shuttle_forever(void);
void slot_outputs_cycle_thread(void);
void buffer_follow_test(int feeders_only);
void trigger_level_show_loop(void);
void buffer_led_test(void);
void hub_feed_back_test(float length);
void feeders_in_out_test(void);
void slot_trigger_thread(uint8_t first, uint8_t last);
void buffer_aging_test(void);
void bldc_aging_test(uint32_t rounds);
void filament_out_back_thread(void);
void feeders_hub_aging_test(void);
void feed_to_buffer_test(void);
void rfid_batch_test(void);
void feeders_voltage_test(void);
void mother_board_test(void);
uint8_t slot_empty_error(uint8_t slot);
void motor_info_print(const struct motor_info *info);
void wheel_init(void);

/* SPI by pin writes (soft_spi.c): what drives the lines, then the bus. */
struct soft_spi_pins {
    void (*direction)(uint8_t line, uint8_t output);
    void (*write)(uint8_t line, uint8_t level);
    uint8_t (*read)(uint8_t line);
};
struct soft_spi {
    const struct soft_spi_pins *pins;
    uint8_t mode;
};
void soft_spi_init(struct soft_spi *spi, const struct soft_spi_pins *pins, int mode);
void soft_spi_transfer(const struct soft_spi *spi, const uint8_t *out, uint8_t *in, uint32_t len);

/* The measuring wheel's encoder (encoder.c), its bus and its pins (odometer_magnetic.c). */
enum { ENCODER_CMD_31, ENCODER_CMD_C0, ENCODER_CMD_ANGLE, ENCODER_CMDS };
union encoder_cmd {
    uint8_t b[4];
    uint32_t word;
};
extern const union encoder_cmd encoder_cmds[ENCODER_CMDS];
extern struct encoder g_encoder;
extern struct encoder_bus g_wheel_bus;
extern struct soft_spi g_wheel_spi;
extern struct soft_spi_pins g_wheel_spi_pins;
uint8_t encoder_cmd_31(const struct encoder *e);
uint8_t encoder_cmd_c0(const struct encoder *e);
uint8_t encoder_reg_read(const struct encoder *e, uint16_t reg, uint8_t *data, uint32_t len);
uint8_t encoder_reg_write(const struct encoder *e, uint16_t reg, const uint8_t *data, uint32_t len);
void encoder_read(struct encoder *e);
int32_t encoder_read_count(struct encoder *e);
int32_t encoder_step(struct encoder *e);
void encoder_zero(struct encoder *e);
void wheel_line_direction(uint8_t line, uint8_t output);
void wheel_line_write(uint8_t line, uint8_t level);
uint8_t wheel_line_read(uint8_t line);
void wheel_bus_init(void);
int wheel_bus_transfer(const uint8_t *out, uint8_t *in, uint32_t len, uint32_t timeout_ms);
void wheel_timer(void *parameter);
void insert_queue_clear(void);
void rfid_i2c_init(uint8_t reader);
void rfid_readers_reset(void);
int rfid_reader_setup(uint8_t reader);

void auto_addr_uid_announce(const struct auto_addr_entry *cmd, uint8_t *addr);
void auto_addr_uid_assign(const struct auto_addr_entry *cmd, uint8_t *addr);
void auto_addr_uid_reply(const struct auto_addr_entry *cmd, uint8_t *addr);
void lcd_glyph_put(uint8_t pos, uint16_t glyph, int mark);
int lcd_probe(void);
void lcd_fill(uint16_t pattern);
void lcd_clear(void);
void lcd_fill_3333(void);
int slot_tag_text(uint8_t *out, uint8_t slot);
void slot_percent_report(uint8_t mask);
uint8_t slot_wait_bits(uint8_t slot);
int slot_output_set(uint8_t slot, uint8_t on, uint8_t save);
int slot_outputs_reset(void);
int hub_any_pin_held_low(void);
int pretension_forward_wait(uint8_t slot);
int pretension_reverse_wait(uint8_t slot);
void hub_run_until_idle(int dir, uint32_t last_ms);
void hub_ramp_down(int dir);
int hub_spin_check(int dir, int32_t ms);
void buffer_free_event(void *args);
void buffer_full_event(void *args);
void hub_command(int op);
int rfid_reg_set(uint8_t reader, uint8_t reg, uint8_t val);
int rfid_reg_get(uint8_t reader, uint8_t reg, uint8_t *out);
void box_state_clear(void);
void led_swap_blink(int32_t ms);
int eeprom_read(uint16_t addr, uint8_t *buf, uint16_t len);
int eeprom_write(uint16_t addr, const uint8_t *data, uint16_t len);
int eeprom_bus_check(void);
void detooth_hub_run(void);
void filament_back_until_still(void);
void ms3791_time_test(int argc, char **argv);
void trigger_detectors_reset_a(void);
void trigger_detectors_reset_b(void);
int at8236_test(int argc, char **argv);
void db_defaults_store(void);
void db_key_check(void);
void standard_mode_switch_poll(void);
void lcd_slot_show(uint32_t n);
void lcd_left_number_show(uint32_t n);
void lcd_right_number_show(int32_t n);
void lcd_513_show(void);
int lcd_blink_test(int32_t ms);
int eeprom_rw_test(void);
int eeprom_auth_block_store(const uint8_t *block);
void slot_output_apply(uint8_t slot, uint8_t on);
void aht10_sample(int argc, char **argv);
void preload_slot_watch(void *param);
void io_pin_test(void);
int feed_until_buffer_full(void);
uint8_t rfid_reg_read(uint8_t reader, uint8_t reg);
int rfid_reg_bits(uint8_t reader, uint8_t reg, uint8_t mask, int set);
int rfid_soft_reset(uint8_t reader);
int rfid_ext_reg_set(uint8_t reader, uint8_t addr, uint8_t val);
int rfid_ext_reg_get(uint8_t reader, uint8_t addr, uint8_t *out);
int rfid_a_wakeup(uint8_t reader, uint8_t antenna);
int rfid_a_anticoll_cl1(uint8_t reader, uint8_t antenna);
int rfid_a_anticoll_cl2(uint8_t reader, uint8_t antenna);
int rfid_a_select_cl1(uint8_t reader, uint8_t antenna);
int rfid_a_select_cl2(uint8_t reader, uint8_t antenna);
int rfid_card_auth(uint8_t reader, uint8_t block, const uint8_t *key, const uint8_t *uid);
int rfid_card_write(uint8_t reader, uint8_t block, const uint8_t *data);
int rfid_card_read(uint8_t reader, uint8_t block, uint8_t *data);
int rfid_card_read_2(uint8_t reader, uint8_t block, uint8_t *data);
int slot_off_hub_forward(uint8_t slot, uint8_t save, uint16_t speed);
void slot_outputs_hub_set(uint8_t on, int dir, int mode);
void lcd_pair_right_show(int32_t n);
void lcd_pair_left_show(int32_t n);
void lcd_slot_digit_put(uint8_t n, int mark);
void lcd_right_level_show(uint8_t n);
void lcd_error_show(uint8_t n);
void lcd_minus_digit_show(uint8_t n);
void lcd_left_level_show(uint32_t n);
void lcd_slot_level_show(uint32_t n);
void box_state_request(uint8_t request);
int slot_state_request(uint8_t slot);
int read_motor_info(int argc, char **argv);
int feed_until_odometer_still(void);
int feed_distance(int arg0, uint32_t mm);
void engine_init(void);
void box_state_set(uint8_t request);
void box_preload_start(void);
void box_halt(void);
void lcd_error_code_show(void);
void lcd_numbers_reset(void);
void lcd_screen_reset(void);
int rfid_reset_checked(uint8_t reader);
int rfid_reg_or(uint8_t reader, uint8_t reg, uint8_t mask);
int slot_output_restore(uint8_t slot);
int slot_on_hub_reverse(uint8_t slot, uint16_t speed, uint8_t save);
int slot_back_until_buffer(uint8_t slot);

/* The answers to the bus commands (rs485.c, rs485_cmds.c) and the inputs and outputs they read and set. */
extern uint8_t g_slots_present;
uint8_t slot_wait_reply(uint8_t slot);
void rfid_key_report(const uint8_t key[16]);
void slot_tags_report(uint8_t bits);
void slot_output_command(uint8_t slot, uint8_t op);
void buffer_command(uint8_t op);
void status_report(void);
int feeders_stop(void);
uint8_t engine_fila_unread(uint8_t slot);
uint8_t hub_input_read(uint8_t i);
void buffer_irq_off(void);
void buffer_irq_on(void);
void input_pins_mode(uint8_t mode);
int input_pins_init(void);
uint8_t slot_pin_low_50ms(uint8_t slot);
/* A spool's tag (tag.c). The readers' two antennas are the slots' in order; a slot's neighbour shares its reader. */
struct slot_readers {
    uint8_t reader[CFS_SLOTS];
    uint8_t antenna[CFS_SLOTS];
    uint8_t neighbour[CFS_SLOTS];
};
/* The tag writes since the start: every one with the tag found, the good and the failed, the use last written, and the
 * millimetres pulled since the print began. */
struct fila_writes {
    uint32_t found;
    uint32_t written;
    uint32_t failed;
    uint32_t used_mm;
    uint32_t total_mm;
};
extern const struct slot_readers g_slot_readers;
extern uint8_t g_rfid_auth_block;
extern uint8_t g_fila_slot;
extern uint8_t g_fila_percent;
extern uint8_t g_rfid_shell_ready;
extern uint8_t g_tag_blocks[3];
extern struct fila_writes g_fila_writes;
extern uint8_t g_fila_neighbour[CFS_SLOTS];
extern uint8_t g_rfid_key[16];
extern struct tag_text g_tag_text[2][2];
extern struct tag_high g_tag_high[2][2];
int rfid_card_activate(uint8_t reader, uint8_t antenna);
int rfid_init_info_read_fm176xx(uint8_t reader, uint8_t antenna, int unread);
int rfid_tag_find(uint8_t reader, uint8_t antenna);
int rfid_tag_read(uint8_t reader, uint8_t antenna, uint8_t tries);
int rfid_tag_read_test(uint8_t reader, uint8_t antenna, uint8_t tries);
int rfid_tag_read_aging(uint8_t reader, uint8_t antenna, uint8_t tries);
uint8_t rfid_uid_get(uint8_t reader, uint8_t antenna, uint8_t *uid);
int rfid_slot_tag_find(uint8_t slot, uint8_t tries);
int rfid_mgr_fila_print(uint8_t slot);
int rfid_mgr_fila_idle(uint8_t slot);
int rfid_mgr_fila_back(uint8_t slot);
int rfid_mgr_fila_save(uint8_t slot, uint8_t percent);
void rfid_mgr_fila_task(void);
void tag_text_print(uint8_t reader, uint8_t antenna);
void tag_high_print(uint8_t reader, uint8_t antenna);
void rfid_reader_start(uint8_t reader);
int rfid_shell(int argc, char **argv);
void margin_estimation_and_read_rfid(uint8_t slot);
void preload_finish(void);
void preload_step(void);
extern uint8_t g_lcd_blink;
extern uint8_t g_eeprom_shell_ready;
void bl24cxx(int argc, char **argv);
void rfid_antenna_set(uint8_t reader, uint8_t mode);
int rfid_card_select(uint8_t reader, uint8_t antenna);
void detooth_test(int argc, char **argv);
int rfid_block_auth_read(uint8_t reader, const uint8_t *uid, const uint8_t *key, uint8_t block, uint8_t *data);
void lcd_error_blink_until_limit(void);
int eeprom_bus_init(void);
/* The per-channel test (channel_test.c, tag_move.c). Its readers' table is a copy of g_slot_readers without the neighbours. */
struct test_readers {
    uint8_t reader[CFS_SLOTS];
    uint8_t antenna[CFS_SLOTS];
};
extern const struct test_readers g_test_readers;
extern struct ch_test g_ch_test;
int tag_at_reader(uint8_t slot);
int slot_back_until_tag(struct ch_test *test, int there, uint8_t slot, int32_t ms);
int try_to_move_2(struct ch_test *test, int there, uint8_t slot, int32_t ms);
int slot_back_past_tag(struct ch_test *test, uint8_t slot, int32_t ms);
int filament_reset_pos(struct ch_test *test, uint8_t slot);
int slot_tag_read_aging(uint8_t slot);
void slot_tag_print(uint8_t slot);
int ch_test_try(struct ch_test *test, uint8_t slot);
void ch_test_round(struct ch_test *test, uint32_t rounds);
void ch_test_run(uint32_t rounds);
void ch_test_print(const struct ch_test *test);
void climate_request(void);
void ch_test_page_show(const struct ch_test *test);
void sensor_test(void);
int feed_start_judge(int mode);
void detooth_reverse(uint8_t slot);
void preload_mode_force(uint8_t slot, uint8_t mode);
void preload_close(void);
uint8_t tag_month_known(uint8_t slot);
uint8_t hub_low_slot(void);
void slot0_output_on_hold(void);
void slot0_output_off_hold(void);
float filament_mm(uint8_t slot);
uint8_t feeder_speed_get(uint8_t slot);
void engine_tag_text_set(uint8_t slot, const struct tag_text *text);
void pretension_run(uint8_t slot);
void slot_preload_done(uint8_t slot);
void led_lines_others(uint8_t skip);
void led_lines_all(void);
int hub_brake_test(void);
void buffer_status_print(void);

void temp_humi(int argc, char **argv);
int other_slots_pull_back(int skip);
int cmd_parse_back_stage2(uint8_t slot);
int mbd_test(int argc, char **argv);
void buffer_irq_init(void);
int buffer_init(void);
/* The bus from the host's side (rs485_receive.c, rs485_dispatch.c). frame is a received frame without its head: the
 * address, the length (what follows it), a status byte, the command, its data; the checksum's place is fixed. */
enum { RX_HEAD, RX_ADDRESS, RX_LENGTH, RX_STATUS, RX_COMMAND, RX_DATA_BYTES, RX_CHECKSUM };
enum { RX_ADDR, RX_LEN, RX_SUB, RX_CMD, RX_DATA };
#define RX_LEN_MIN 3
#define RX_FRAME_CRC 0x68
#define RX_FRAME_BYTES 0x69
struct rs485_rx {
    uint8_t state;
    uint8_t left;
    uint8_t frame[RX_FRAME_BYTES];
    uint8_t at_6b;
    uint32_t deadline;
};
_Static_assert(sizeof(struct rs485_rx) == 0x70, "struct rs485_rx follows the image");
/* RT-Thread's struct rt_semaphore. */
struct semaphore {
    uint32_t at_00[8];
};
extern struct semaphore g_heartbeat_sem;
extern struct rs485_rx g_rs485_rx;
extern struct buf g_rs485_loop;
extern uint8_t g_rs485_loop_pool[0x105];
extern uint8_t g_box_state_shown;
extern uint8_t g_last_command;
int32_t rt_sem_init(void *sem, const char *name, uint32_t value, uint8_t flag);
int32_t rt_sem_take(void *sem, int32_t timeout);
int32_t rt_sem_release(void *sem);
uint32_t rt_device_read(void *device, int32_t pos, void *out, uint32_t size);
uint32_t rt_tick_get_millisecond(void);
void srand(unsigned int seed);
int rand(void);
void auto_addr_reply_take(const uint8_t *frame);
int auto_addr_poll(uint8_t *addr);
void rs485_rx_init(struct rs485_rx *rx);
void rs485_receive(struct rs485_rx *rx, void *device);
void box_state_show(void);
void command_dispatch(const uint8_t *frame, uint32_t last_byte_tick);
void inputs_report(uint8_t which);
void wheel_command(uint8_t op);
void preload_command(const uint8_t *data);
void mode_report(void);
void init_flags_report(void);
void output_b0_command(uint8_t on);
void float_to_frame(uint8_t *out, float value);
int task_test(int argc, char **argv);
int feed_top_to_hub(uint8_t slot);
int slots_pull_back(uint8_t slot, int far, uint8_t *mask);
int forced_preload(uint8_t mask, uint8_t mode);
void cmd_feed_process_2(uint8_t slot, uint8_t stage, uint8_t mm);
void cmd_feed_process_3(uint8_t slot, uint8_t stage, uint8_t speed, uint16_t mm);
void retrude_command(uint8_t slot, uint8_t far);
void extrude_model2_command(uint8_t slot);
int device_uid(void);
int check_state(void);

/* Loading and unloading (feeding.c, pull_back.c, motor_block.c): 0 or the error the host gets, by the numbers of the
 * decode's host table (cfs_feed.decode.md, section 4). */
enum {
    ERR_STATE = 3,
    ERR_NOT_AT_HUB = 5,
    ERR_EXTRUDE_2 = 6,
    ERR_NO_FILAMENT = 8,
    ERR_NOT_PAST_HUB = 9,
    ERR_FEED_TIME = 0x0a,
    ERR_FEED_TOO_FAR = 0x0b,
    ERR_FEED_STILL = 0x0c,
    ERR_BUFFER_NOT_FULL = 0x0d,
    ERR_EXTRUDER = 0x0e,
    ERR_RETRUDE_1 = 0x13,
    ERR_HUB_NOT_CLEAR = 0x14,
    ERR_SLOT_OUT = 0x16,
    ERR_SLOT_EMPTY = 0x17,
    ERR_ALL_OUT = 0x18,
    ERR_MOTOR_BLOCK = 0x19,
    ERR_PULL_BACK_TIME = 0x1a,
    ERR_MOTOR_LOAD = 0x22,
    ERR_FILAMENT = 0x50,
    ERR_SPEED = 0x51,
    ERR_ENWIND = 0x52
};
/* Counts of like readings in a row, per detector and slot, and the count each detector last ran with. */
extern uint32_t g_trigger_counts[TRIGGERS][CFS_SLOTS];
extern uint16_t g_trigger_last[TRIGGERS];
extern uint8_t g_stage_error;
extern uint8_t *g_stage_addr;
extern uint32_t g_block_rounds;
extern struct timer g_detooth_timer;
extern struct timer g_block_timer;
extern uint8_t g_slot_inputs[CFS_SLOTS];
extern uint8_t g_hub_inputs[CFS_SLOTS];
int32_t float_bits(float f);
int hundredths(float v);
int hundredths_abs(float v);
void odometer_print(const char *format, const char *who, float mm);
void motors_stop(uint8_t slot, int all);
int hub_input_wait(uint8_t slot, uint32_t polls, int level, uint8_t in_a_row);
int feed_to_hub(uint8_t slot, int retry);
int feed_hub_outside(uint8_t slot, int retry);
int feed_prepare(uint8_t slot);
int cmd_parse_out_stage1(uint8_t slot);
int cmd_parse_out_stage1_mode3(uint8_t slot);
uint8_t feed_stage_of_frame(const uint8_t *frame);
uint8_t feed_stage_poll(void);
int feed_until_stage7(void);
int feed_stage8(uint32_t mm);
int pull_back_hub(uint8_t slot, int retry);
int pull_back_hub_sensor(uint8_t slot, int retry);
void forced_preload_slot(uint8_t slot, uint8_t mode);
void engine_mode_restore(void);
void motor_block_timer(void *parameter);
void reverse_detooth_arm(void);
void reverse_detooth_set(int argc, char **argv);
int feeders_stop_0(void);
uint8_t feeder_stopped(uint8_t slot);
int hardware_init_info(void);

/* The motors (feeder_drive.c, hub_drive.c). */
struct pid_gains {
    float kp;
    float ki;
    float kd;
};
extern struct feeder_gains g_feeder_gains;
extern struct pid_gains g_hub_gains;
extern struct timer g_adc_print_timer;
float feeder_voltage(int16_t slot);
void feeder_timer(void *parameter);
void feeder_drive_init(int16_t slot);
void feeder_run(int16_t slot, uint16_t speed);
void feeder_dir_set(int16_t slot, uint16_t dir);
void feeder_voltage_timer(void *parameter);
int at8236_adc_test(int argc, char **argv);
int at8236_adc_timer(void);
int at8236_pid_set(int argc, char **argv);
void hub_speed_timer(void *parameter);
void hub_drive_init(void);
void hub_dir_set(uint8_t on);
void hub_run(uint32_t speed);
void hub_forward(uint16_t speed);
void hub_reverse(uint16_t speed);
void hub_stop(void);
void hub_load_reset(void);
void hub_trim_set(int32_t output);
int hub_init(void);
int ms3791_test(int argc, char **argv);
int ms3791_read_fg(void);
int ms3791_pid_set(int argc, char **argv);

void secure_chip_detect(void);
void firmware_version_print(void);
void box_init(void);
int mode_start(uint8_t mode);

/* What mode_start runs by the mode the database keeps (key 6): standard, then the factory's tests, by our names. */
enum {
    MODE_STANDARD,
    MODE_BOX_AGING,
    MODE_CHANNELS,
    MODE_RFID_AUTHENTICATION = 6,
    MODE_FEEDERS_HUB_AGING,
    MODE_CHANNELS_LONG = 11,
    MODE_OUT_BACK,
    MODE_HUB_AGING,
    MODE_BUFFER_AGING,
    MODE_SLOT_TRIGGERS,
    MODE_MOTHER_BOARD,
    MODE_RFID_BATCH,
    MODE_FEEDERS_IN_OUT,
    MODE_HUB_FEED_BACK,
    MODE_BUFFER_LEDS,
    MODE_TRIGGER_LEVEL,
    MODE_ALL_FORWARD,
    MODE_ALL_BACK,
    MODE_FEEDERS_FORWARD,
    MODE_FEEDERS_BACK,
    MODE_HUB_FORWARD,
    MODE_HUB_BACK,
    MODE_SLOT0_OFF,
    MODE_SLOT0_ON,
    MODE_BUFFER_FOLLOW,
    MODE_FEEDERS_CYCLE,
    MODE_CLIMATE,
    MODE_HUB_SHUTTLE,
    MODE_RFID_ENDURANCE,
    MODE_HUB_WATCH,
    MODE_FEEDER_AGING,
    MODE_FEED_TO_BUFFER,
    MODE_MAIN_BOARD
};
extern uint32_t g_slot_trigger_counts[CFS_SLOTS];
extern struct thread g_rfid_authentication_thread;
extern uint32_t g_rfid_authentication_stack[0x800 / 4];
void rfid_authentication_thread(void *parameter);
int rfid_authentication_start(void);
void switch_mode_test(int argc, char **argv);
void print_buffer_aging(int argc);
void print_top_PE_aging(int argc);

/* The aging tests (aging.c), rounds over the slots first to last: 1 on the first failure, g_aging naming it. */
int aging_slot_high_trigger(uint8_t ch, uint8_t mode, uint16_t count);
int aging_slot_low_trigger(uint8_t ch, uint8_t mode, uint16_t count);
int aging_hub_high_trigger(uint8_t ch, uint8_t mode, uint16_t count);
int aging_hub_low_trigger(uint8_t ch, uint8_t mode, uint16_t count);
void aging_ok_print(void);
int box_aging(uint8_t rounds, uint8_t first, uint8_t last);
int feeder_aging(uint8_t rounds, uint8_t first, uint8_t last);
void mode_switch_thread(void);
void box_aging_run(uint8_t rounds, uint8_t first, uint8_t last);
int box_aging_mode_test(int argc, char **argv);

#endif
