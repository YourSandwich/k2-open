/* cfs0 app: functions_app_l3up.tsv's RAM objects in stock's RW part, those that start with a value first, for the board
 * build (see ../app/ram.c). GPLv3. */
#include "cfs0.h"
#include "app_l3up.h"

const char *g_database_stores[DB_TABLES] = {"gd32_flash"};

struct encoder_bus g_wheel_bus = {wheel_bus_init, wheel_bus_transfer};
struct soft_spi_pins g_wheel_spi_pins = {wheel_line_direction, wheel_line_write, wheel_line_read};

uint8_t *g_rs485_addr = &g_box_addr;
struct speeds *g_speed_params = &g_speeds;
const char *g_rs485_name = "uart1";

struct feeder_gains g_feeder_gains = {.bkp = 2, .bki = 8, .outkp = 6, .outki = 160};
struct pid_gains g_hub_gains = {.kp = 1, .ki = 0.75f};
struct speeds *g_feed_speeds = &g_speeds;
uint8_t *g_stage_addr = &g_box_addr;
struct speeds *g_stage_speeds = &g_speeds;

uint8_t *g_lcd_addr = &g_box_addr;
uint8_t g_lcd_blink = 1;
uint8_t g_rfid_auth_block = 0x40;
uint8_t g_fila_slot = CFS_SLOTS;
uint8_t g_tag_blocks[3] = {4, 5, 6};
uint8_t g_fila_neighbour[CFS_SLOTS] = {1, 0, 3, 2};

const char *g_board_test_names[BOARD_TESTS] = {
    "EEPROM",      "BLDC",        "BDC0",        "BDC1",        "BDC2",        "BDC3",
    "RED1LIMIT1",  "RED2LIMIT2",  "RED3LIMIT3",  "RED4LIMIT4",  "BLUE1LIMIT5", "BLUE2LIMIT6",
    "BLUE3LIMIT7", "BLUE4LIMIT8", "BUF_LIMIT1/BUF_LIMIT2",      "CS/RD",       "WR/DAT",
    "ADDR_A/BG_CTL", "ADDR_B/IO_POWER", "HUM/TEM", "AHT30",     "ODOMETER",    "RFID0",       "RFID1"};
int32_t g_input_pins[INPUT_PINS] = {55, 54, 53, 52, 74, 73, 72, 71, BUF_LIMIT_1_PIN, BUF_LIMIT_2_PIN};
struct led_pins g_led_pins[CFS_SLOTS] = {{23, 38}, {20, 39}, {21, 40}, {22, 41}};
struct rfid_i2c_pins g_rfid_pins[2] = {{.scl = 24, .sda = 25}, {.scl = 26, .sda = 27}};
uint8_t g_buffer_targets[2] = {2, 1};
uint32_t g_word_200001cc = 1;
uint32_t g_words_2000001c[2] = {11, 12};

uint32_t g_chip_uid[3] CFS0_RW(g_chip_uid);
uint8_t g_slots_present CFS0_RW(g_slots_present);
uint8_t g_stage_error CFS0_RW(g_stage_error);
uint16_t g_trigger_last[TRIGGERS] CFS0_RW(g_trigger_last);
uint32_t g_block_rounds CFS0_RW(g_block_rounds);
struct test_state g_test_state CFS0_RW(g_test_state);
struct mode_switch g_mode_switch CFS0_RW(g_mode_switch);
uint8_t g_eeprom_shell_ready CFS0_RW(g_eeprom_shell_ready);
struct soft_spi g_wheel_spi CFS0_RW(g_wheel_spi);
struct aht10 g_aht10 CFS0_RW(g_aht10);
uint8_t rfid_key_cached CFS0_RW(rfid_key_cached);
uint8_t g_fila_percent CFS0_RW(g_fila_percent);
uint8_t g_rfid_shell_ready CFS0_RW(g_rfid_shell_ready);
struct fila_writes g_fila_writes CFS0_RW(g_fila_writes);
uint8_t g_box_state_shown CFS0_RW(g_box_state_shown);
void *g_rs485_device CFS0_RW(g_rs485_device);
uint8_t g_byte_20000524 CFS0_RW(g_byte_20000524);
struct buffer_state g_buffer_state CFS0_RW(g_buffer_state);
struct database_state g_database CFS0_RW(g_database);
uint32_t g_db_key5 CFS0_RW(g_db_key5);
uint16_t g_aging_trigger_last[TRIGGERS] CFS0_RW(g_aging_trigger_last);
