/* CFS Pro main board: the tests of the factory, one endless program a mode, and the check of a bare board,
 * 0x08006ac8-0x0800a467 of cfs6_236. GPLv3. */
#include "app.h"
#include "box.h"
#include "bus.h"
#include "lcd.h"
#include "tag.h"
#include <stdio.h>

#define SETTINGS_ADDRESS 0x0803f000
#define ALL_SLOTS 0xf
#define PIN_BOARD_LED 5

/* What a test tells: on the debugger's channel, and on the serial port while box_test_get() is set (_write). */
#define PRINT(...)                                                                                                     \
    do {                                                                                                               \
        log_printf(0, __VA_ARGS__);                                                                                    \
        printf(__VA_ARGS__);                                                                                           \
    } while (0)
#define PRINT_HEAD(version)                                                                                            \
    do {                                                                                                               \
        PRINT("**********************************************\n");                                                     \
        PRINT("TEST INFO:\n  %s\n  version: %s\n  build time: %s %s\n", __func__, version, __DATE__, __TIME__);        \
        PRINT("**********************************************\n\n");                                                   \
    } while (0)

enum test_mode {
    TEST_MACHINE = 1,
    TEST_FEEDER,
    TEST_BLDC,
    TEST_INSERT,
    TEST_RFID,
    TEST_MOTOR_LIFE1,
    TEST_MOTOR_LIFE2,
    TEST_MOTOR_LIFE3,
    TEST_BLDC_LIFE,
    TEST_RFID_LOOP,
    TEST_PRELOAD,
    TEST_EMC,
    TEST_PTC,
    TEST_LCD,
    TEST_RFID2,
    TEST_DRY,
    TEST_HUB,
    TEST_FAN,
    TEST_RFID_WRITE,
    TEST_FILA_MGR,
    TEST_BOARD,
    TEST_FAN2,
    TEST_BUFFER
};
enum { RESULT_GOOD = 1, RESULT_BAD };

/* The settings' page of the flash: mode, slot (1 to 4, 255 is all) and number of rounds. */
struct test_settings {
    uint32_t mode;
    uint32_t slot;
    uint32_t count;
    uint32_t at_0c[13];
};

/* What the check of a bare board found, 1 is good; the names are the reply's. */
enum board_part {
    PART_BLDC,
    PART_BDC,
    PART_BUFFER_PINS = PART_BDC + SLOTS,
    PART_HUB_PINS = PART_BUFFER_PINS + SLOTS,
    PART_PTC_POWER = PART_HUB_PINS + SLOTS,
    PART_FAN,
    PART_LCD_SELECT = PART_FAN + HEAT_CHAMBERS,
    PART_LCD_CLOCK,
    PART_LCD_RESET,
    PART_DOOR,
    PART_SENSOR = PART_DOOR + HEAT_CHAMBERS,
    PART_NTC = PART_SENSOR + 3,
    PART_RFID = PART_NTC + HEAT_CHAMBERS,
    PARTS = PART_RFID + 2
};

static uint32_t machine_count;
static uint32_t rfid_count;
static uint32_t preload_count;
volatile uint8_t test_result = 0; /* ind.c reads it as a plain byte */
static uint32_t machine_back_errors[SLOTS];
static uint32_t buffer_empty_count;
static uint32_t feeder_errors[SLOTS];
static uint32_t bldc_errors[SLOTS];
static uint32_t preload_feed_errors[SLOTS];
static uint32_t machine_buffer_errors[SLOTS];
static uint32_t machine_det_errors[SLOTS];
static uint32_t machine_hub_errors[SLOTS];
static uint32_t rfid2_found[SLOTS];
static uint32_t loop_found[SLOTS];
static uint32_t buffer_full_count;
static uint32_t insert_count[SLOTS];
static uint8_t parts[PARTS];
static uint32_t dry_minutes;
static uint8_t is_slot_changed;
uint8_t test_rfid_measured = 0;
static uint32_t rfid2_read[SLOTS];
static uint32_t loop_read[SLOTS];
static uint32_t preload_rfid_errors[SLOTS];
static uint32_t machine_total[SLOTS];
static uint32_t feeder_total[SLOTS];
static uint32_t bldc_total[SLOTS];
static uint32_t rfid_total[SLOTS];
static uint32_t rfid2_total[SLOTS];
static uint32_t write_total[SLOTS];
static uint32_t life1_count;
static uint32_t life2_count;
static uint32_t life3_count;
static uint32_t bldc_life_count;
static uint32_t loop_total[SLOTS];
static uint32_t preload_total[SLOTS];
static struct fm15_tag write_tags[SLOTS];
static struct test_settings settings;
static struct rt_thread test_thread;
static uint8_t test_stack[2048];
static struct rt_timer test_timer;
static uint8_t test_slot = 0xff;

static const char *const part_names[PARTS] = {
    "BLDC", "BDC0", "BDC1", "BDC2", "BDC3", "5CH_DET1BUFF1", "5CH_DET2BUFF2", "5CH_DET3BUFF3", "5CH_DET4BUFF4",
    "CH1_DET", "CH2_DET", "CH3_DET", "CH4_DET", "PTC_PWR_EN", "PTC_FAN1", "PTC_FAN2", "LCD_CS_RD", "LCD_SCL_SDA",
    "LCD_RST_PWR", "DOOR1_LEDK", "DOOR2_LEDK", "AHT30_0", "AHT30_1", "AHT30_2", "NTC_0", "NTC_1", "RFID0", "RFID1",
};
static const uint8_t write_speeds[SLOTS] = {220, 220, 220, 220};

void test_settings_load(void)
{
    settings = *(const struct test_settings *)SETTINGS_ADDRESS;
}

void test_settings_save(void)
{
    flash_erase(SETTINGS_ADDRESS, 1);
    flash_write(SETTINGS_ADDRESS, (const uint32_t *)&settings, sizeof settings / 4);
}

int _write(int file, char *data, int size)
{
    if (data == NULL || size <= 0) {
        return 0;
    }
    for (int i = 0; i < size; i++) {
        uint8_t byte = data[i];
        if (box_test_get()) {
            uart_put(0, byte);
        }
    }
    return size;
}

void test_mode_set(uint8_t mode)
{
    test_settings_load();
    if (settings.mode != mode) {
        settings.mode = mode;
        test_settings_save();
        rt_thread_mdelay(100);
        system_reset();
    }
}

uint8_t test_mode_get(void)
{
    return settings.mode < 100 ? settings.mode : 0;
}

int test_value_set(const uint8_t *data, uint8_t length)
{
    test_settings_load();
    uint32_t value = (data[1] << 24) + (data[2] << 16) + data[4] + (data[3] << 8);
    if (data[0] == 1) {
        if ((value < 1 || value > SLOTS) && value != 0xff) {
            return 1;
        }
        if (settings.slot != value) {
            settings.slot = value;
            test_settings_save();
            is_slot_changed = 1;
        }
        return 0;
    }
    if (data[0] == 2) {
        if (value < 1 || value > 100000) {
            return 1;
        }
        if (settings.count != value) {
            settings.count = value;
            test_settings_save();
            is_slot_changed = 1;
        }
        return 0;
    }
    return 1;
}

void api_test_mode_machine_aging(void)
{
    static uint32_t machine_rounds;
    uint8_t error;

    if (settings.slot - 1 < SLOTS) {
        test_slot = settings.slot - 1;
        is_slot_changed = 1;
    }
    machine_rounds = 0;
    machine_count = settings.count;
    if (machine_count < 10 || machine_count > 100000) {
        machine_count = 99;
    }
    rt_thread_mdelay(1000);
    PRINT_HEAD("V1.0.4");
    rt_thread_mdelay(3000);
    do {
        error = api_motor_back_hub_all();
        if (error) {
            log_printf(0, "back hub all:error code=%d\n", error);
            rt_thread_mdelay(1000);
        }
    } while (error);
    lcd_test_table(machine_total, machine_det_errors, machine_hub_errors, machine_buffer_errors, machine_back_errors,
                   TEST_MACHINE);
    while (1) {
        PRINT("\n==========================MACHING AGING %d times ==============================\n", machine_count);
        PRINT("CH  total  error  feed   back\n");
        machine_rounds++;
        for (uint8_t i = 0; i < SLOTS; i++) {
            if (feed_det_get() >> i & 1 && machine_total[i] < machine_count) {
                uint16_t tries = 30;
                do {
                    error = api_motor_back_hub_all();
                    if (error) {
                        log_printf(0, "back hub all:error code=%d\n", error);
                        rt_thread_mdelay(1000);
                    }
                } while (--tries && error);
                if (error) {
                    machine_count = 0;
                    log_printf(0, "back hub all:error code=%d aging_count = 0\n", error);
                    continue;
                }
                machine_total[i]++;
                if (api_motor_feed_det(i) == 0) {
                    if (api_motor_feed_hub_gear(i) == 0) {
                        if (api_motor_feed_to_buffer_full(i, 180, 1000)) {
                            machine_buffer_errors[i]++;
                            goto end;
                        }
                    } else {
                        machine_hub_errors[i]++;
                        goto end;
                    }
                } else {
                    machine_det_errors[i]++;
                    goto end;
                }
                rt_thread_mdelay(1000);
                if (api_motor_back_hub(i)) {
                    machine_back_errors[i]++;
                    goto end;
                }
                rt_thread_mdelay(1000);
            }
            PRINT("CH%d %05d  %05d  %05d  %05d  %05d\n", i + 1, machine_total[i], machine_det_errors[i],
                  machine_hub_errors[i], machine_buffer_errors[i], machine_back_errors[i]);
            lcd_test_table(machine_total, machine_det_errors, machine_hub_errors, machine_buffer_errors,
                           machine_back_errors, TEST_MACHINE);
        }
        rt_thread_mdelay(1000);
        PRINT("\n");
        if (machine_rounds >= machine_count) {
            uint8_t slots = feed_det_get();
            uint8_t is_done = 1;
            for (uint8_t i = 0; i < SLOTS; i++) {
                if (slots >> i & 1 && machine_total[i] < machine_count) {
                    is_done = 0;
                }
            }
            if (is_done) {
                break;
            }
        }
    }
end:
    test_result = RESULT_GOOD;
    for (uint8_t i = 0; i < SLOTS; i++) {
        uint8_t errors = machine_det_errors[i] + machine_hub_errors[i] + machine_buffer_errors[i] +
                         machine_back_errors[i];
        if (errors) {
            test_result = RESULT_BAD;
            break;
        }
    }
    while (1) {
        PRINT("\n====================end total:%d,aging:%d===================================\n", machine_rounds,
              machine_count);
        PRINT("CH  total  error  feed   back\n");
        for (uint8_t i = 0; i < SLOTS; i++) {
            PRINT("CH%d %05d  %05d  %05d  %05d  %05d\n", i + 1, machine_total[i], machine_det_errors[i],
                  machine_hub_errors[i], machine_buffer_errors[i], machine_back_errors[i]);
            lcd_test_table(machine_total, machine_det_errors, machine_hub_errors, machine_buffer_errors,
                           machine_back_errors, TEST_MACHINE);
            rt_thread_mdelay(2000);
        }
        PRINT("\n");
        rt_thread_mdelay(2000);
    }
}

void api_test_mode_feeder_aging(void)
{
    uint8_t slots = ALL_SLOTS;
    uint8_t error;

    rt_thread_mdelay(2000);
    PRINT_HEAD("V1.0.1");
    if (settings.slot - 1 < SLOTS) {
        test_slot = settings.slot - 1;
        is_slot_changed = 1;
    }
    while (1) {
        if (is_slot_changed) {
            is_slot_changed = 0;
            for (uint8_t i = 0; i < SLOTS; i++) {
                feeder_total[i] = 0;
                feeder_errors[i] = 0;
            }
            slots = test_slot < SLOTS ? 1 << test_slot : ALL_SLOTS;
        }
        PRINT("\n=========================FEEDER MOTOR==================================\n");
        PRINT("CH  total  error\n");
        for (uint8_t i = 0; i < SLOTS; i++) {
            uint8_t filled = feed_det_get();
            if ((filled & slots) >> i & 1) {
                do {
                    error = api_motor_back_hub_all();
                    if (error) {
                        log_printf(0, "back hub all:error code=%d\n", error);
                        rt_thread_mdelay(1000);
                    }
                } while (error);
                feeder_total[i]++;
                log_printf(0, "feeder feed CH%d\n", i + 1);
                if (api_motor_feed_det(i)) {
                    feeder_errors[i]++;
                } else {
                    api_motor_feed_hub_gear(i);
                    feeder_forward(i, 255);
                    rt_thread_mdelay(4000);
                    feeder_stop(i);
                }
                rt_thread_mdelay(1000);
            }
            PRINT("CH%d %05d  %05d\n", i + 1, feeder_total[i], feeder_errors[i]);
        }
        rt_thread_mdelay(1000);
        PRINT("\n");
    }
}

void api_test_mode_bldc_aging(void)
{
    rt_thread_mdelay(1000);
    PRINT_HEAD("V1.0.0");
    while (1) {
        if (is_slot_changed) {
            is_slot_changed = 0;
            for (uint8_t i = 0; i < SLOTS; i++) {
                bldc_total[i] = 0;
                bldc_errors[i] = 0;
            }
        }
        PRINT("\n=========================FEEDER(BLDC) MOTOR==================================\n");
        PRINT("CH  total  error\n");
        for (uint8_t i = 0; i < SLOTS; i++) {
            if (feed_det_get() >> i & 1) {
                uint8_t is_late = 1;
                bldc_total[i]++;
                log_printf(0, "feeder feed CH%d\n", i + 1);
                hub_forward(250);
                rt_tick_t start = rt_tick_get();
                while (rt_tick_get() - start < 15000) {
                    if (buffer_get() == BUFFER_FULL) {
                        is_late = 0;
                        break;
                    }
                    rt_thread_mdelay(10);
                }
                hub_stop();
                uint32_t ms = rt_tick_get() - start;
                rt_thread_mdelay(2000);
                if (ms < 5000) {
                    ms = 4000;
                } else {
                    ms -= 1000;
                }
                log_printf(0, "feeder back CH%d,use:%d\n", i + 1, ms);
                hub_backward(250);
                rt_thread_mdelay(ms);
                hub_stop();
                if (is_late) {
                    bldc_errors[i]++;
                }
                rt_thread_mdelay(1000);
            }
            PRINT("CH%d %05d  %05d\n", i + 1, bldc_total[i], bldc_errors[i]);
        }
        rt_thread_mdelay(1000);
        PRINT("\n");
    }
}

void test_detect_count(uint8_t slot)
{
    if (slot < SLOTS) {
        insert_count[slot]++;
    }
}

void api_test_mode_fila_insert_aging(void)
{
    for (uint8_t i = 0; i < SLOTS; i++) {
        insert_count[i] = 0;
    }
    PRINT_HEAD("V1.0.0");
    while (1) {
        PRINT("\n============================================\n");
        for (uint8_t i = 0; i < SLOTS; i++) {
            PRINT("CH%d insert times: %d; ", i + 1, insert_count[i]);
        }
        PRINT("\n============================================\n");
        rt_thread_mdelay(3000);
        lcd_test_values(insert_count[0], insert_count[1], insert_count[2], insert_count[3], 0, TEST_INSERT);
    }
}

/* Winds a tag back until its reader is free again; 0 is good. */
static uint8_t test_rfid_move_outside(uint8_t slot)
{
    uint8_t was_far = 0;

    feeder_backward(slot, 200);
    rt_tick_t start = rt_tick_get();
    LOG_D("TEST", "%s CH%d\n", __func__, slot + 1);
    while (rt_tick_get() - start < 2000) {
        uint8_t found = tag_find(slot, 1);
        if (found == 1) {
            rt_thread_mdelay(500);
            feeder_stop(slot);
            log_printf(0, "%s CH%d use=%dms\n", __func__, slot + 1, rt_tick_get() - start);
            return 0;
        }
        if (found == 2) {
            was_far = 1;
        } else if (found == 0 && was_far) {
            rt_thread_mdelay(200);
            feeder_stop(slot);
            return 0;
        }
        rt_thread_mdelay(100);
    }
    feeder_stop(slot);
    return 1;
}

void api_test_mode_rfid_aging(void)
{
    static uint32_t rfid_rounds;
    uint32_t not_found[SLOTS] = {0};
    uint32_t not_read[SLOTS] = {0};
    uint8_t slots = ALL_SLOTS;

    if (settings.slot - 1 < SLOTS) {
        test_slot = settings.slot - 1;
        is_slot_changed = 1;
        slots = 1 << test_slot;
    }
    rfid_rounds = 0;
    rfid_count = settings.count;
    if (rfid_count < 10 || rfid_count > 100000) {
        rfid_count = 99;
    }
    rt_thread_mdelay(3000);
    PRINT_HEAD("V1.0.4");
    if (tag_init() == 0) {
        log_printf(0, "rfid_init ok\n");
    }
    test_rfid_move_outside(0);
    test_rfid_move_outside(1);
    test_rfid_move_outside(2);
    test_rfid_move_outside(3);
    lcd_test_results(rfid_total, not_found, not_read, TEST_RFID);
    log_printf(0, "rfid_aging start\n");
    while (1) {
        if (is_slot_changed) {
            is_slot_changed = 0;
            for (uint8_t i = 0; i < SLOTS; i++) {
                rfid_total[i] = 0;
                not_found[i] = 0;
                not_read[i] = 0;
            }
            rfid_rounds = 0;
            slots = test_slot < SLOTS ? 1 << test_slot : ALL_SLOTS;
        }
        PRINT("\n=================================================================\n");
        PRINT("CH  total  find  read\n");
        rt_tick_t round_start = rt_tick_get();
        for (uint8_t i = 0; i < SLOTS; i++) {
            if (slots >> i & 1 && rfid_total[i] < rfid_count) {
                uint8_t is_found = 0;
                uint8_t is_read = 0;
                uint8_t found = 0;
                rfid_total[i]++;
                feeder_backward(i, 165);
                rt_tick_t start = rt_tick_get();
                LOG_D("TEST", "RFID CH%d,start\n", i + 1);
                while (!tick_elapsed(rt_tick_get(), start, 15000)) {
                    if (tag_find(i, 1) == 0) {
                        is_found = 1;
                        found++;
                        if (found == 1) {
                            rt_thread_mdelay(30);
                        }
                        LOG_D("TEST", "RFID CH%d,find ok\n", i + 1);
                        feeder_stop(i);
                        if (tag_read(i, 3) == 0) {
                            log_printf(0, "RFID CH%d,read ok use:%dms\n", i + 1, rt_tick_get() - start);
                            is_read = 1;
                            test_rfid_move_outside(i);
                            break;
                        }
                        log_printf(0, "RFID CH%d,use:%dms\n", i + 1, rt_tick_get() - start);
                        feeder_backward(i, 130);
                    }
                    rt_thread_mdelay(10);
                }
                feeder_stop(i);
                LOG_D("TEST", "RFID CH%d,end find_num=%d\n", i + 1, found);
                if (!is_found) {
                    not_found[i]++;
                }
                if (!is_read) {
                    not_read[i]++;
                }
                rt_thread_mdelay(100);
            }
            PRINT("CH%d %05d  %05d  %05d\n", i + 1, rfid_total[i], not_found[i], not_read[i]);
            lcd_test_results(rfid_total, not_found, not_read, TEST_RFID);
        }
        log_printf(0, "RFID total,read ok use:%dms\n", rt_tick_get() - round_start);
        rfid_rounds++;
        if (rfid_rounds >= rfid_count) {
            uint8_t is_done = 1;
            for (uint8_t i = 0; i < SLOTS; i++) {
                if (slots >> i & 1 && rfid_total[i] < rfid_count) {
                    is_done = 0;
                }
            }
            if (is_done) {
                break;
            }
        }
        rt_thread_mdelay(100);
        PRINT("\n");
    }
    test_result = RESULT_GOOD;
    for (uint8_t i = 0; i < SLOTS; i++) {
        if (not_found[i] || not_read[i]) {
            test_result = RESULT_BAD;
            break;
        }
    }
    while (1) {
        for (uint8_t i = 0; i < SLOTS; i++) {
            PRINT("CH%d %05d  %05d  %05d\n", i + 1, rfid_total[i], not_found[i], not_read[i]);
            lcd_test_results(rfid_total, not_found, not_read, TEST_RFID);
            rt_thread_mdelay(2000);
        }
    }
}

void api_test_mode_rfid_aging2(void)
{
    uint8_t slots = ALL_SLOTS;

    if (settings.slot - 1 < SLOTS) {
        test_slot = settings.slot - 1;
        is_slot_changed = 1;
        slots = 1 << test_slot;
    }
    rt_thread_mdelay(3000);
    PRINT_HEAD("V1.0.4");
    if (tag_init() == 0) {
        log_printf(0, "rfid_init ok\n");
    }
    log_printf(0, "rfid_aging start\n");
    while (1) {
        if (is_slot_changed) {
            is_slot_changed = 0;
            for (uint8_t i = 0; i < SLOTS; i++) {
                rfid2_total[i] = 0;
                rfid2_found[i] = 0;
                rfid2_read[i] = 0;
            }
            slots = test_slot < SLOTS ? 1 << test_slot : ALL_SLOTS;
        }
        PRINT("\n=========================RFID AGING2==================================\n");
        PRINT("CH  total  find  read\n");
        for (uint8_t i = 0; i < SLOTS; i++) {
            if (slots >> i & 1) {
                rfid2_total[i]++;
                feeder_backward(i, 165);
                rt_tick_t start = rt_tick_get();
                log_printf(0, "RFID CH%d,start\n", i + 1);
                while (rt_tick_get() - start < 60000) {
                    if (tag_find(i, 2) == 0) {
                        rt_thread_mdelay(8000);
                        rt_tick_t turn_start = rt_tick_get();
                        while (rt_tick_get() - start < 60000) {
                            if (tag_find(i, 2) == 0) {
                                log_printf(0, "RFID CH%d,find ok\n", i + 1);
                                log_printf(0, "RFID CH%d,use:%dms\n", i + 1, rt_tick_get() - turn_start);
                                rfid2_found[i]++;
                                if (tag_read(i, 3) == 0) {
                                    rfid2_read[i]++;
                                    log_printf(0, "RFID CH%d,read ok\n", i + 1);
                                }
                                test_rfid_move_outside(i);
                                break;
                            }
                        }
                        break;
                    }
                }
                feeder_stop(i);
                log_printf(0, "RFID CH%d,end\n", i + 1);
                rt_thread_mdelay(1000);
            }
            PRINT("CH%d %05d  %05d  %05d\n", i + 1, rfid2_total[i], rfid2_found[i], rfid2_read[i]);
            lcd_test_values(rfid2_total[i], rfid2_found[i], rfid2_read[i], 0, i + 1, TEST_RFID2);
        }
        rt_thread_mdelay(1000);
        PRINT("\n");
    }
}

uint8_t test_tag_read(uint8_t slot, uint8_t tries)
{
    uint8_t error = 0;

    if (slot >= SLOTS) {
        return 5;
    }
    struct fm15_tag *tag = &write_tags[slot];
    if (tries == 0) {
        tries = 1;
    }
    for (uint8_t i = 0; i < tries; i++) {
        if (i > 0) {
            error = rfid_detect_tag(tag);
            if (error) {
                continue;
            }
        }
        error = fm15_tag_read(tag);
        if (error == 0) {
            break;
        }
    }
    return error;
}

void api_test_mode_rfid_write_aging(void)
{
    static uint32_t write_good[SLOTS];
    uint8_t slots;

    rt_thread_mdelay(3000);
    PRINT_HEAD("V1.0.4");
    lcd_test_values(0, 0, 0, 0, 0, TEST_RFID_WRITE);
    if (tag_init() == 0) {
        log_printf(0, "rfid_init ok\n");
    }
    while (1) {
        slots = 0;
        for (uint8_t i = 0; i < SLOTS; i++) {
            struct fm15_tag *tag = &write_tags[i];
            rfid_reader_select(i);
            tag->reader = 41;
            feeder_backward(i, 165);
            rt_tick_t start = rt_tick_get();
            log_printf(0, "RFID CH%d,start\n", i + 1);
            while (rt_tick_get() - start < 10000) {
                if (rfid_detect_tag(tag) == 0) {
                    log_printf(0, "RFID CH%d,find ok\n", i + 1);
                    feeder_stop(i);
                    if (test_tag_read(i, 3) == 0) {
                        slots |= 1 << i;
                        log_printf(0, "RFID CH%d,read ok\n", i + 1);
                    }
                    rt_thread_mdelay(1000);
                    break;
                }
                rt_thread_mdelay(10);
            }
            feeder_stop(i);
        }
        if (slots == ALL_SLOTS) {
            break;
        }
        rt_thread_mdelay(5000);
        log_printf(0, "rfid_write_aging read fail\n");
    }
    log_printf(0, "rfid_write_aging start\n");
    while (1) {
        PRINT("\n========================= RFID WRITE ===================================\n");
        PRINT("CH  total  write\n");
        for (uint8_t i = 0; i < SLOTS; i++) {
            rfid_reader_select(i);
            if (slots >> i & 1) {
                struct fm15_tag *tag = &write_tags[i];
                write_total[i]++;
                feeder_backward(i, write_speeds[i]);
                rt_tick_t start = rt_tick_get();
                while (rt_tick_get() - start < 10000) {
                    if (rfid_detect_tag(tag) == 0) {
                        uint32_t used = tag->used + 1;
                        if (fm15_life_update(tag, used) == 0) {
                            write_good[i]++;
                            log_printf(0, "RFID CH%d, used=%dmm,time=%dms,write ok\n", i + 1, used,
                                       rt_tick_get() - start);
                        }
                        rt_thread_mdelay(1000);
                        break;
                    }
                }
                feeder_stop(i);
                rt_thread_mdelay(1000);
            }
            PRINT("CH%d %05d  %05d\n", i + 1, write_total[i], write_good[i]);
            lcd_test_values(write_total[i], write_good[i], 0, 0, i + 1, TEST_RFID_WRITE);
        }
        rt_thread_mdelay(1000);
        PRINT("\n");
    }
}

void api_test_mode_fila_mgr_aging(void)
{
    uint8_t percent = 0;

    rt_thread_mdelay(1000);
    PRINT_HEAD("V1.0.0");
    lcd_test_values(0, 0, 0, 0, 0, TEST_FILA_MGR);
    while (1) {
        uint8_t slot;
        while (1) {
            slot = box_slot(feed_det_get());
            if (slot < SLOTS) {
                if (tag_is_creality(slot)) {
                    break;
                }
                rt_thread_mdelay(2000);
            }
            rt_thread_mdelay(1000);
        }
        uint8_t tries = 21;
        while (--tries) {
            if (box_mode_get() == BOX_IDLE) {
                break;
            }
            rt_thread_mdelay(1000);
        }
        uint8_t error = 0;
        tries = 11;
        while (--tries) {
            error = api_motor_feed_hub_gear(slot);
            if (error == 0) {
                log_printf(0, "feed hub gear ok\n");
                break;
            }
        }
        if (error) {
            log_printf(0, "feed hub gear error\n");
            break;
        }
        PRINT("\n========================= FILA MGR AGING START ==========================\n");
        tag_track_start(slot);
        hub_forward(120);
        uint8_t seconds = 0;
        uint8_t is_good;
        tries = 10;
        while (1) {
            if (hub_det_get() & 1 << slot) {
                if (!tag_is_tracked(slot)) {
                    tag_track_start(slot);
                    if (--tries == 0) {
                        hub_stop();
                        log_printf(0, "print error\n");
                        is_good = 0;
                        break;
                    }
                } else {
                    tries = 10;
                }
                rt_thread_mdelay(1000);
                seconds++;
                if (seconds < 5) {
                    continue;
                }
            } else {
                rt_thread_mdelay(500);
                hub_stop();
                log_printf(0, "hub det error\n");
                is_good = 1;
                break;
            }
            percent = tag_percent(slot);
            PRINT("\n========================= FILA MGR AGING RUNING ========================\n");
            PRINT("CH%d percent=%d\n\n", slot + 1, percent);
            lcd_test_values(percent, 0, 0, 0, slot + 1, TEST_FILA_MGR);
        }
        do {
            PRINT("CH%d percent=%d\n", slot + 1, percent);
            lcd_test_values(percent, percent, 0, 0, slot + 1, TEST_FILA_MGR);
            rt_thread_mdelay(5000);
        } while (!is_good);
    }
    while (1) {
        PRINT("fail\n");
        lcd_test_values(percent | 0x80000000, percent, 0, 0, 0, TEST_FILA_MGR);
        rt_thread_mdelay(5000);
    }
}

void api_test_mode_motor_life1_aging(void)
{
    rt_thread_mdelay(3000);
    PRINT_HEAD("V1.0.0");
    while (1) {
        PRINT("\n========================= MOTOR LIFE1==================================\n");
        for (uint8_t i = 0; i < SLOTS; i++) {
            feeder_forward(i, 255);
        }
        rt_thread_mdelay(10000);
        feeder_stop(0);
        feeder_stop(1);
        feeder_stop(2);
        feeder_stop(3);
        rt_thread_mdelay(10000);
        life1_count++;
        PRINT("motor life aging <1> count=%d(max:60000)\n", life1_count);
        if (life1_count >= 60000) {
            while (1) {
                rt_thread_mdelay(10000);
                PRINT("motor life aging <1> count=%d(max:60000) end\n", life1_count);
            }
        }
    }
}

void api_test_mode_motor_life2_aging(void)
{
    rt_thread_mdelay(3000);
    PRINT_HEAD("V1.0.0");
    while (1) {
        PRINT("\n========================= MOTOR LIFE2==================================\n");
        for (uint8_t i = 0; i < SLOTS; i++) {
            feeder_forward(i, 255);
        }
        rt_thread_mdelay(4000);
        feeder_stop(0);
        feeder_stop(1);
        feeder_stop(2);
        feeder_stop(3);
        rt_thread_mdelay(5000);
        for (uint8_t i = 0; i < SLOTS; i++) {
            feeder_backward(i, 250);
        }
        rt_thread_mdelay(4000);
        feeder_stop(0);
        feeder_stop(1);
        feeder_stop(2);
        feeder_stop(3);
        rt_thread_mdelay(5000);
        life2_count++;
        PRINT("motor life aging <2> count=%d(max:25000)\n", life2_count);
        if (life2_count >= 25000) {
            while (1) {
                rt_thread_mdelay(10000);
                PRINT("motor life aging <2> count=%d(max:25000) end\n", life2_count);
            }
        }
    }
}

void api_test_mode_motor_life3_aging(void)
{
    rt_thread_mdelay(3000);
    PRINT_HEAD("V1.0.0");
    while (1) {
        PRINT("\n========================= MOTOR LIFE3==================================\n");
        for (uint8_t i = 0; i < SLOTS; i++) {
            feeder_forward(i, 255);
        }
        rt_thread_mdelay(26000);
        feeder_stop(0);
        feeder_stop(1);
        feeder_stop(2);
        feeder_stop(3);
        rt_thread_mdelay(20000);
        for (uint8_t i = 0; i < SLOTS; i++) {
            feeder_backward(i, 250);
        }
        rt_thread_mdelay(26000);
        feeder_stop(0);
        feeder_stop(1);
        feeder_stop(2);
        feeder_stop(3);
        rt_thread_mdelay(20000);
        life3_count++;
        PRINT("motor life aging <3> count=%d(max:10000)\n", life3_count);
        if (life3_count >= 10000) {
            while (1) {
                rt_thread_mdelay(10000);
                PRINT("motor life aging <3> count=%d(max:10000) end\n", life3_count);
            }
        }
    }
}

void api_test_mode_bldc_life_aging(void)
{
    rt_thread_mdelay(3000);
    PRINT_HEAD("V1.0.0");
    while (1) {
        PRINT("\n========================= BLDC LIFE==================================\n");
        hub_forward(255);
        rt_thread_mdelay(26000);
        hub_stop();
        rt_thread_mdelay(10000);
        hub_backward(255);
        rt_thread_mdelay(26000);
        hub_stop();
        rt_thread_mdelay(10000);
        bldc_life_count++;
        PRINT("bldc life aging count=%d(max:not)\n", bldc_life_count);
    }
}

void api_test_mode_rfid_loop(void)
{
    uint8_t slots = ALL_SLOTS;

    if (settings.slot - 1 < SLOTS) {
        test_slot = settings.slot - 1;
        is_slot_changed = 1;
        slots = 1 << test_slot;
    }
    rt_thread_mdelay(3000);
    PRINT_HEAD("V1.0.4");
    if (tag_init() == 0) {
        log_printf(0, "rfid_init ok\n");
    }
    log_printf(0, "rfid_loop start\n");
    while (1) {
        if (is_slot_changed) {
            is_slot_changed = 0;
            for (uint8_t i = 0; i < SLOTS; i++) {
                loop_total[i] = 0;
                loop_found[i] = 0;
                loop_read[i] = 0;
            }
            slots = test_slot < SLOTS ? 1 << test_slot : ALL_SLOTS;
        }
        PRINT("\n==========================RFID LOOP==================================\n");
        PRINT("CH  total  find  read\n");
        for (uint8_t i = 0; i < SLOTS; i++) {
            if (slots >> i & 1) {
                loop_total[i]++;
                rt_tick_t start = rt_tick_get();
                log_printf(0, "RFID CH%d,start\n", i + 1);
                while (rt_tick_get() - start < 2000) {
                    if (tag_find(i, 1) == 0) {
                        PRINT("RFID CH%d,find ok\n", i + 1);
                        loop_found[i]++;
                        if (tag_read(i, 3) == 0) {
                            loop_read[i]++;
                            PRINT("RFID CH%d,read ok\n", i + 1);
                        }
                        log_printf(0, "RFID CH%d,use:%dms\n", i + 1, rt_tick_get() - start);
                        break;
                    }
                }
                log_printf(0, "RFID CH%d,end\n", i + 1);
                rt_thread_mdelay(1000);
            }
            PRINT("CH%d %05d  %05d  %05d\n", i + 1, loop_total[i], loop_found[i], loop_read[i]);
            lcd_test_values(loop_total[i], loop_found[i], loop_read[i], 0, i + 1, TEST_RFID_LOOP);
        }
        rt_thread_mdelay(1000);
        PRINT("\n");
    }
}

void api_test_mode_preload_aging(void)
{
    static uint32_t preload_rounds;

    preload_count = settings.count;
    if (preload_count < 10 || preload_count > 10000) {
        preload_count = 99;
    }
    rt_thread_mdelay(3000);
    PRINT_HEAD("V1.0.0");
    lcd_test_results(preload_total, preload_feed_errors, preload_rfid_errors, TEST_PRELOAD);
    while (1) {
        PRINT("\n========================PRELOAD AGING %d times ===========================\n", preload_count);
        PRINT("CH  total  feed_error  rfid_error\n");
        uint8_t slots = feed_det_get();
        for (uint8_t i = 0; i < SLOTS; i++) {
            if (slots >> i & 1 && preload_total[i] < preload_count) {
                uint8_t tries = 2;
                preload_total[i]++;
                while (tries--) {
                    uint8_t result;
                    preload_done_clear();
                    box_preload_wanted_set(1 << i);
                    rt_tick_t start = rt_tick_get();
                    result = 1;
                    test_rfid_measured = 0;
                    while (!tick_elapsed(rt_tick_get(), start, rt_tick_from_millisecond(80000))) {
                        if (preload_done(&result)) {
                            preload_done_clear();
                            break;
                        }
                        rt_thread_mdelay(100);
                    }
                    if (result) {
                        if (tries == 0) {
                            preload_feed_errors[i]++;
                        }
                    } else {
                        if (test_rfid_measured == 0) {
                            preload_rfid_errors[i]++;
                        }
                        break;
                    }
                }
            }
            PRINT("CH%d %05d  %05d  %05d\n", i + 1, preload_total[i], preload_feed_errors[i], preload_rfid_errors[i]);
            lcd_test_results(preload_total, preload_feed_errors, preload_rfid_errors, TEST_PRELOAD);
        }
        rt_thread_mdelay(1000);
        PRINT("\n");
        preload_rounds++;
        if (preload_rounds >= preload_count) {
            uint8_t is_done = 1;
            for (uint8_t i = 0; i < SLOTS; i++) {
                if (slots >> i & 1 && preload_total[i] < preload_count) {
                    is_done = 0;
                }
            }
            if (is_done) {
                break;
            }
        }
    }
    test_result = RESULT_GOOD;
    for (uint8_t i = 0; i < SLOTS; i++) {
        if (preload_feed_errors[i] > 2 || preload_rfid_errors[i] > 2) {
            test_result = RESULT_BAD;
            break;
        }
    }
    while (1) {
        PRINT("\n========================PRELOAD AGING END============================\n");
        PRINT("CH  total  feed_error  rfid_error\n");
        for (uint8_t i = 0; i < SLOTS; i++) {
            PRINT("CH%d %05d  %05d  %05d\n", i + 1, preload_total[i], preload_feed_errors[i], preload_rfid_errors[i]);
            lcd_test_results(preload_total, preload_feed_errors, preload_rfid_errors, TEST_PRELOAD);
            rt_thread_mdelay(2500);
        }
        PRINT("\n");
    }
}

void api_test_mode_hard_emc_aging(void)
{
    static uint32_t emc_count;
    uint8_t slots = ALL_SLOTS;
    uint8_t error;

    rt_thread_mdelay(1000);
    PRINT_HEAD("V1.0.0");
    rt_thread_mdelay(3000);
    do {
        error = api_motor_back_hub_all();
        if (error) {
            log_printf(0, "back hub all:error code=%d\n", error);
            rt_thread_mdelay(1000);
        }
    } while (error);
    dry_set(0, DRY_HEAT, 85, 20, 60);
    dry_set(1, DRY_HEAT, 85, 20, 60);
    while (1) {
        PRINT("\n=================================================================\n");
        PRINT("hardware EMC test count=%d!!!!!\n", emc_count);
        emc_count++;
        for (uint8_t i = 0; i < SLOTS; i++) {
            if (slots >> i & 1) {
                feeder_backward(i, 255);
                hub_backward(255);
                rt_tick_t start = rt_tick_get();
                log_printf(0, "RFID CH%d,start\n", i + 1);
                while (rt_tick_get() - start < 5000) {
                    if (tag_find(i, 1) == 0) {
                        log_printf(0, "RFID CH%d,find ok\n", i + 1);
                        if (tag_read(i, 3) == 0) {
                            log_printf(0, "RFID CH%d,read ok\n", i + 1);
                        }
                    }
                }
                hub_stop();
                feeder_stop(i);
                start = rt_tick_get();
                while (rt_tick_get() - start < 5000) {
                    if (tag_find(i, 1) == 0) {
                        log_printf(0, "RFID CH%d,find ok\n", i + 1);
                        if (tag_read(i, 3) == 0) {
                            log_printf(0, "RFID CH%d,read ok\n", i + 1);
                        }
                    }
                }
                log_printf(0, "RFID CH%d,end\n", i + 1);
            }
        }
        rt_thread_mdelay(1000);
    }
}

void api_test_mode_hard_ptc_aging(void)
{
    static uint32_t ptc_count;

    rt_thread_mdelay(2000);
    PRINT_HEAD("V1.0.0");
    while (1) {
        PRINT("\n=================================================================\n");
        PRINT("hardware PTC test count=%d!!!!!\n", ptc_count);
        ptc_count++;
        heat_ptc_start(0, 100);
        heat_ptc_start(1, 100);
        heat_fan_start(0, 100);
        heat_fan_start(1, 100);
        rt_thread_mdelay(60000);
        heat_ptc_stop(0);
        heat_ptc_stop(1);
        rt_thread_mdelay(60000);
        if (ptc_count >= 10000) {
            while (1) {
                rt_thread_mdelay(10000);
                PRINT("hardware PTC test count=%d!!!!!\n", ptc_count);
                lcd_test_values(ptc_count, 0, 0, 0, 0, TEST_PTC);
            }
        }
        lcd_test_values(ptc_count, 0, 0, 0, 0, TEST_PTC);
    }
}

void api_test_mode_hard_lcd_aging(void)
{
    static uint32_t lcd_count;

    rt_thread_mdelay(2000);
    PRINT_HEAD("V1.0.0");
    while (1) {
        PRINT("\n=================================================================\n");
        PRINT("hardware LCD test count=%d!!!!!\n", lcd_count);
        lcd_count++;
        lcd_colour(LCD_RED);
        rt_thread_mdelay(3000);
        lcd_colour(LCD_GREEN);
        rt_thread_mdelay(3000);
        lcd_colour(LCD_BLUE);
        rt_thread_mdelay(3000);
    }
}

/* Both chambers have to reach 85 degrees within 45 minutes; the humidity after 75, 795 and 1515 minutes is shown. */
void api_test_mode_dry_aging(void)
{
    uint8_t air[2];
    uint8_t left[3] = {0, 0, 0};
    uint8_t right[3] = {0, 0, 0};
    uint8_t shown[4];
    uint8_t left_highest = 0;
    uint8_t right_highest = 0;
    uint32_t left_minutes = 0;
    uint32_t right_minutes = 0;
    uint8_t left_error = 0;
    uint8_t right_error = 0;

    rt_thread_mdelay(3000);
    PRINT_HEAD("V1.0.0");
    while (1) {
        if (heat_ac_connected()) {
            break;
        }
        rt_thread_mdelay(2000);
        PRINT("dry aging wait ac connect!!!!!\n");
        lcd_test_values(0x80000000, 0, 0, 0, 0, TEST_DRY);
    }
    api_dry_send(0, DRY_HEAT, 85, 20, 45);
    api_dry_send(1, DRY_HEAT, 85, 20, 45);
    while (1) {
        PRINT("\n=================================================================\n");
        PRINT("dry aging minute=%d!!!!!\n", dry_minutes);
        dry_minutes++;
        for (uint8_t i = 0; i < 6; i++) {
            int ntc = heat_ntc_get(0);
            dry_air(0, air);
            shown[0] = ntc / 10;
            shown[1] = air[0];
            if (air[0] >= 85 && left_minutes == 0) {
                left_minutes = dry_minutes;
            }
            ntc = heat_ntc_get(1);
            dry_air(1, air);
            shown[2] = ntc / 10;
            shown[3] = air[0];
            if (air[0] >= 85 && right_minutes == 0) {
                right_minutes = dry_minutes;
            }
            uint8_t error = dry_error(0);
            if (error) {
                left_error = error;
            }
            error = dry_error(1);
            if (error) {
                right_error = error;
            }
            if (left_highest < shown[0]) {
                left_highest = shown[0];
            }
            if (right_highest < shown[2]) {
                right_highest = shown[2];
            }
            if (dry_minutes >= 10) {
                if (left_highest < 80 && left_error == 0) {
                    left_error = 4;
                }
                if (right_highest < 80 && right_error == 0) {
                    right_error = 4;
                }
            }
            if (left_error) {
                left[0] = left_error | 0x80;
            }
            if (right_error) {
                right[0] = right_error | 0x80;
            }
            lcd_test_drying(dry_minutes, left_minutes, right_minutes, left, right, TEST_DRY);
            lcd_test_percents(shown);
            rt_thread_mdelay(10000);
        }
        if ((left_error && right_error) || dry_minutes >= 45) {
            break;
        }
    }
    api_dry_send(0, DRY_OFF, 0, 0, 0);
    api_dry_send(1, DRY_OFF, 0, 0, 0);
    if (left_minutes && right_minutes) {
        test_result = RESULT_GOOD;
    } else {
        test_result = RESULT_BAD;
        if (left_minutes == 0) {
            left_minutes = 0x80000000 | 45;
        }
        if (right_minutes == 0) {
            right_minutes = 0x80000000 | 45;
        }
    }
    while (dry_minutes < 75) {
        lcd_test_drying(dry_minutes, left_minutes, right_minutes, left, right, TEST_DRY);
        lcd_test_percents(shown);
        PRINT("dry aging minute=%d!!!!!\n", dry_minutes);
        rt_thread_mdelay(60000);
        dry_minutes++;
    }
    if (left_error == 0) {
        dry_air(0, air);
        left[0] = air[1];
    }
    if (right_error == 0) {
        dry_air(1, air);
        right[0] = air[1];
    }
    while (1) {
        lcd_test_drying(dry_minutes, left_minutes, right_minutes, left, right, TEST_DRY);
        lcd_test_percents(shown);
        PRINT("dry aging minute=%d!!!!!\n", dry_minutes);
        rt_thread_mdelay(60000);
        dry_minutes++;
        if (dry_minutes == 795) {
            dry_air(0, air);
            left[1] = air[1];
            dry_air(1, air);
            right[1] = air[1];
        }
        if (dry_minutes == 1515) {
            dry_air(0, air);
            left[2] = air[1];
            dry_air(1, air);
            right[2] = air[1];
        }
    }
}

/* The input has to show the opposite of the output. */
uint8_t pins_inverted_check(uint8_t in, uint8_t out)
{
    rt_pin_mode(in, PIN_PULL_UP);
    rt_pin_mode(out, PIN_OUTPUT);
    rt_pin_write(out, 1);
    rt_thread_mdelay(10);
    if (rt_pin_read(in) != 0) {
        return 1;
    }
    rt_pin_write(out, 0);
    rt_thread_mdelay(10);
    if (rt_pin_read(in) != 1) {
        return 2;
    }
    return 0;
}

uint8_t pins_inverted_test(uint8_t in, uint8_t out)
{
    if (pins_inverted_check(in, out)) {
        rt_thread_mdelay(10);
        return pins_inverted_check(in, out);
    }
    return 0;
}

uint8_t pins_check(uint8_t in, uint8_t out)
{
    rt_pin_mode(in, PIN_INPUT);
    rt_pin_mode(out, PIN_OUTPUT);
    rt_pin_write(out, 1);
    rt_thread_mdelay(10);
    if (rt_pin_read(in) != 1) {
        return 1;
    }
    rt_pin_write(out, 0);
    rt_thread_mdelay(10);
    if (rt_pin_read(in) != 0) {
        return 2;
    }
    return 0;
}

uint8_t pins_check_twice(uint8_t in, uint8_t out)
{
    if (pins_check(in, out)) {
        return pins_check(in, out);
    }
    return 0;
}

uint8_t pins_test(uint8_t a, uint8_t b)
{
    uint8_t error = pins_check_twice(a, b);
    if (error) {
        return error;
    }
    error = pins_check_twice(b, a);
    if (error) {
        return error + 2;
    }
    return 0;
}

void test_error_show(uint8_t error)
{
    if (error) {
        log_printf(0, "NG !!!, ret %d\n", error);
    } else {
        log_printf(0, "OK\n");
    }
}

uint8_t test_reader(uint8_t reader)
{
    uint8_t slot = reader * 2;
    uint8_t error = tag_find(slot, 5);
    if (error == 0) {
        error = tag_read(slot, 5);
    }
    if (error) {
        log_printf(0, "ID %d, no card detected. ", reader);
    }
    return error;
}

int test_sensor(uint8_t id)
{
    int error;
    uint16_t humidity;
    int16_t temperature;

    for (uint8_t i = 0; i < 3; i++) {
        error = sensor_start(id);
        if (error == 0) {
            rt_thread_mdelay(100);
            error = sensor_read(id, &humidity, &temperature);
            if (error == 0) {
                if (humidity > 1000 || temperature < -400 || temperature > 1200) {
                    return 1;
                }
                return 0;
            }
        }
        rt_thread_mdelay(10);
    }
    return error;
}

void test_parts_show(void)
{
    uint8_t id[12];
    char text[32];

    box_chip_id(id);
    sprintf(text, "%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x", id[0], id[1], id[2], id[3], id[4], id[5], id[6],
            id[7], id[8], id[9], id[10], id[11]);
    box_test_set(1);
    PRINT("{");
    for (uint8_t i = 0; i < PARTS; i++) {
        PRINT("\"%s\": %d, ", part_names[i], parts[i]);
    }
    PRINT("\"uuid\": \"%s\"", text);
    PRINT("}\r\n");
    box_test_set(0);
}

void test_feeder_currents(void)
{
    uint8_t is_bad[SLOTS] = {0};

    for (uint8_t back = 0; back < 2; back++) {
        uint8_t forward = back ^ 1;
        for (uint8_t i = 0; i < SLOTS; i++) {
            bdc_run(i, forward, 255);
        }
        log_printf(0, "=======bdc detect========\n");
        rt_thread_mdelay(500);
        for (uint8_t i = 0; i < SLOTS; i++) {
            float volts = bdc_volts(i);
            log_printf(0, "%d vol:%d.%03dV  ", i, (int)volts, abs((int)(volts * 1000)) % 1000);
            if (volts < 0.009f && !is_bad[i]) {
                is_bad[i] = 1;
                parts[PART_BDC + i] = 0;
                log_printf(0, "========ERROR========\n");
                switch (i) {
                case 0:
                    log_printf(0, "IDETA_ADC_MCU:PB1\n");
                    log_printf(0, "YA_PWM_1:PD12\n");
                    log_printf(0, "YA_PWM_2:PD13\n");
                    break;
                case 1:
                    log_printf(0, "IDETB_ADC_MCU:PB0\n");
                    log_printf(0, "YB_PWM_1:PD14\n");
                    log_printf(0, "YB_PWM_2:PD15\n");
                    break;
                case 2:
                    log_printf(0, "IDETC_ADC_MCU:PC5\n");
                    log_printf(0, "YC_PWM_1:PC8\n");
                    log_printf(0, "YC_PWM_2:PC9\n");
                    break;
                case 3:
                    log_printf(0, "IDETD_ADC_MCU:PC4\n");
                    log_printf(0, "YD_PWM_1:PC6\n");
                    log_printf(0, "YD_PWM_2:PC7\n");
                    break;
                }
            }
        }
        log_printf(0, "\n");
    }
    log_printf(0, "bdc stop \n");
    for (uint8_t i = 0; i < SLOTS; i++) {
        bdc_run(i, 0, 0);
    }
}

#define TEST_PINS(text, a, b, test, part)                                                                              \
    do {                                                                                                               \
        log_printf(0, text);                                                                                           \
        log_printf(0, "pin%d, pin%d: ", a, b);                                                                         \
        error = test(a, b);                                                                                            \
        test_error_show(error);                                                                                        \
        parts[part] = error == 0;                                                                                      \
        errors += error;                                                                                               \
    } while (0)

void test_pins(void)
{
    uint8_t error;
    uint8_t errors = 0;

    log_printf(0, "========== GPIO TEST ==========\n");
    TEST_PINS("5CH_DET1(in&out)/5CH_BUFF1(in&out): TP85/TP91: ", 1, 50, pins_test, PART_BUFFER_PINS);
    TEST_PINS("5CH_DET2(in&out)/5CH_BUFF2(in&out): TP86/TP93: ", 2, 51, pins_test, PART_BUFFER_PINS + 1);
    TEST_PINS("5CH_DET3(in&out)/5CH_BUFF3(in&out): TP88/TP97: ", 3, 52, pins_test, PART_BUFFER_PINS + 2);
    TEST_PINS("5CH_DET4(in&out)/5CH_BUFF4(in&out): TP87/TP100: ", 4, 53, pins_test, PART_BUFFER_PINS + 3);
    TEST_PINS("CH1_G_DET(in&out)/CH1_DET(in&out): TP53/TP58: ", 65, 32, pins_test, PART_HUB_PINS);
    TEST_PINS("CH2_G_DET(in&out)/CH2_DET(in&out): TP59/TP60: ", 66, 33, pins_test, PART_HUB_PINS + 1);
    TEST_PINS("CH3_G_DET(in&out)/CH3_DET(in&out): TP61/TP72: ", 67, 34, pins_test, PART_HUB_PINS + 2);
    TEST_PINS("CH4_G_DET(in&out)/CH4_DET(in&out): TP73/TP75: ", 68, 35, pins_test, PART_HUB_PINS + 3);
    heat_ptc_timer_stop();
    TEST_PINS("PTC_PWR1(in&out)/PTC_PWR2(in&out): J39_3/J39_4: ", 72, 73, pins_test, PART_PTC_POWER);
    heat_ptc_timer_start();
    TEST_PINS("PTC_FAN_FG1(in)/PTC_FAN_PWM1(out): TP102/TP104: ", 76, 75, pins_inverted_test, PART_FAN);
    TEST_PINS("PTC_FAN_FG2(in)/PTC_FAN_PWM2(out): TP115/TP116: ", 79, 78, pins_inverted_test, PART_FAN + 1);
    TEST_PINS("LCD_CS(in&out)/LCD_RD(in&out): TP47/TP48: ", 57, 43, pins_test, PART_LCD_SELECT);
    TEST_PINS("LCD_SCL(in&out)/LCD_SDA(in&out): TP49/TP50: ", 42, 44, pins_test, PART_LCD_CLOCK);
    TEST_PINS("LCD_RST(in&out)/LCD_PWR(in&out): TP143/TP144: ", 45, 56, pins_test, PART_LCD_RESET);
    TEST_PINS("DOOR1(in)/LCD_LEDK(out): TP113/TP51: ", 46, 21, pins_inverted_test, PART_DOOR);
    TEST_PINS("DOOR2(in)/LCD_LEDK(out): TP127/TP51: ", 47, 21, pins_inverted_test, PART_DOOR + 1);
    log_printf(0, "========== GPIO TEST: %s ==========\n\n", errors == 0 ? "OK" : "NG!!!");
}

void board_led_toggle(void)
{
    rt_pin_toggle(PIN_BOARD_LED);
}

void test_timer_run(void *parameter)
{
    board_led_toggle();
}

void main_pcb_test_mode(void)
{
    uint8_t error;
    uint8_t errors = 0;

    log_printf(0, "%s v1.0\n", __func__);
    settings.mode = TEST_BOARD;
    memset(parts, 1, sizeof parts);
    log_printf(0, "============PTC FAN VCC test============\n");
    log_printf(0, "PTC FAN EN\n");
    rt_pin_mode(74, PIN_OUTPUT);
    rt_pin_mode(77, PIN_OUTPUT);
    rt_pin_write(74, 1);
    rt_pin_write(77, 1);
    rt_pin_mode(18, PIN_OUTPUT);
    rt_pin_write(18, 1);
    rt_pin_mode(30, PIN_OUTPUT);
    rt_pin_write(30, 1);
    rt_pin_mode(31, PIN_OUTPUT);
    rt_pin_write(31, 1);
    rt_pin_mode(PIN_BOARD_LED, PIN_OUTPUT);
    rt_timer_start(&test_timer);
    log_printf(0, "============BLDC test============\n");
    log_printf(0, "Look at the BLDC\n");
    for (uint8_t feeding = 0; feeding < 2; feeding++) {
        if (bldc_test_run(feeding, 1000)) {
            log_printf(0, "========ERROR========\n");
            log_printf(0, "FG1:PD0\n");
            log_printf(0, "PWM:PA0\n");
            parts[PART_BLDC] = 0;
        }
        if (bldc_test_stop()) {
            log_printf(0, "========ERROR========\n");
            log_printf(0, "BRAKE:PA15\n");
            parts[PART_BLDC] = 0;
        }
    }
    bldc_stop();
    log_printf(0, "============BDC test============\n");
    test_feeder_currents();
    log_printf(0, "============gpio test============\n");
    test_pins();
    log_printf(0, "============Temp&Hum test============\n");
    for (uint8_t i = 0; i < HEAT_CHAMBERS; i++) {
        if (test_sensor(i)) {
            log_printf(0, "========ERROR========,id=%d\n", i);
            parts[PART_SENSOR + i] = 0;
        }
    }
    log_printf(0, "========== NTC TEST ==========\n");
    for (uint8_t i = 0; i < HEAT_CHAMBERS; i++) {
        if (heat_ntc_get(i) < -150) {
            log_printf(0, "========ERROR========,CH=%d\n", i);
            parts[PART_NTC + i] = 0;
        }
    }
    log_printf(0, "========== RFID TEST ==========\n");
    for (uint8_t i = 0; i < 2; i++) {
        log_printf(0, "rfid %d: ", i);
        error = test_reader(i);
        test_error_show(error);
        parts[PART_RFID + i] = error == 0;
        errors += error;
    }
    log_printf(0, "========== RFID TEST: %s ==========\n\n", errors == 0 ? "OK" : "NG !!!");
    log_printf(0, "=====================FINISH TEST=====================\n");
    test_parts_show();
    rt_thread_mdelay(500);
    test_parts_show();
    rt_thread_mdelay(500);
    test_parts_show();
    rt_thread_mdelay(500);
    rt_timer_stop(&test_timer);
}

void api_test_mode_hub_aging(float way)
{
    uint32_t rounds = 0;

    rt_thread_mdelay(3000);
    PRINT_HEAD("V1.0.1");
    lcd_test_values(0, 0, 0, 0, 0, TEST_HUB);
    while (1) {
        uint8_t slots;
        while (1) {
            slots = hub_det_get();
            if (slots) {
                break;
            }
            rt_thread_mdelay(10);
        }
        uint8_t slot = box_slot(slots);
        if (slot >= SLOTS) {
            continue;
        }
        log_printf(0, "current ch[%d]", slot);
        float start = motor_odom_get(slot);
        motor_direction(slot, 1);
        hub_forward(80);
        uint8_t speed = 80;
        float now = start;
        while (now - start < 10) {
            now = motor_odom_get(slot);
            if (hub_det_get() == 0) {
                hub_stop();
                goto next;
            }
            rt_thread_mdelay(10);
            if (speed < 245) {
                speed += 10;
                hub_forward(speed);
                log_printf(0, "%s feed speed=%d\n", __func__, speed);
            }
        }
        while (now - start < way) {
            now = motor_odom_get(slot);
            rt_thread_mdelay(20);
        }
        hub_backward(80);
        motor_direction(slot, 0);
        rt_thread_mdelay(1000);
        now = motor_odom_get(slot);
        speed = 80;
        while (now - start > 10) {
            now = motor_odom_get(slot);
            rt_thread_mdelay(10);
            if (hub_det_get() == 0) {
                hub_stop();
                goto next;
            }
            if (speed < 245) {
                speed += 10;
                hub_backward(speed);
                LOG_D("TEST", "%s back speed=%d\n", __func__, speed);
            }
        }
        rt_thread_mdelay(1000);
        hub_stop();
        while (1) {
            if (hub_det_get() == 0) {
                break;
            }
            rt_thread_mdelay(20);
        }
        log_printf(0, "%s finish test\n", __func__);
        rounds++;
        lcd_test_values(rounds, 0, 0, 0, 0, TEST_HUB);
    next:;
    }
}

void api_test_mode_fan_aging(void)
{
    static uint32_t fan_count;

    rt_thread_mdelay(2000);
    PRINT_HEAD("V1.0.0");
    lcd_test_values(fan_count, 0, 0, 0, 0, TEST_FAN);
    while (1) {
        PRINT("\n=================================================================\n");
        PRINT("PTC heating fan test count=%d!!!!!\n", fan_count);
        fan_count++;
        log_printf(0, "[%d]PTC heating fan start\n", rt_tick_get());
        heat_fan_start(0, 100);
        heat_fan_start(1, 100);
        rt_thread_mdelay(15000);
        log_printf(0, "[%d]PTC heating fan stop\n", rt_tick_get());
        heat_fan_stop(0);
        heat_fan_stop(1);
        rt_thread_mdelay(15000);
        if (fan_count >= 8640) {
            while (1) {
                rt_thread_mdelay(10000);
                PRINT("PTC heating fan test count=%d!!!!!\n", fan_count);
                lcd_test_values(fan_count, 0, 0, 0, 0, TEST_FAN);
            }
        }
        lcd_test_values(fan_count, 0, 0, 0, 0, TEST_FAN);
    }
}

void api_test_mode_fan2_aging(void)
{
    static uint32_t fan2_count;

    rt_thread_mdelay(2000);
    PRINT_HEAD("V1.0.0");
    lcd_test_values(fan2_count, 0, 0, 0, 0, TEST_FAN2);
    PRINT("\n=================================================================\n");
    PRINT("PTC heating fan test count=%d!!!!!\n", fan2_count);
    fan2_count++;
    log_printf(0, "[%d]PTC heating fan start\n", rt_tick_get());
    heat_fan_start(0, 100);
    heat_fan_start(1, 100);
    rt_thread_mdelay(6000);
    uint16_t left = heat_fan_rpm(0);
    uint16_t right = heat_fan_rpm(1);
    if (left >= 5000 && right >= 5000) {
        test_result = RESULT_GOOD;
    } else {
        test_result = RESULT_BAD;
    }
    while (1) {
        lcd_test_values(fan2_count, left, right, 0, 1, TEST_FAN2);
        rt_thread_mdelay(10000);
    }
}

void api_test_mode_buffer_aging(void)
{
    uint32_t counts[2];

    rt_thread_mdelay(2000);
    PRINT_HEAD("V1.0.0");
    counts[0] = buffer_empty_count;
    counts[1] = buffer_full_count;
    lcd_test_counts(counts, 2, TEST_BUFFER);
    uint8_t before = buffer_get();
    while (1) {
        uint8_t now = buffer_get();
        if (before != now) {
            if (now == BUFFER_EMPTY) {
                buffer_empty_count++;
            } else if (now == BUFFER_FULL) {
                buffer_full_count++;
            }
            counts[0] = buffer_empty_count;
            counts[1] = buffer_full_count;
            lcd_test_counts(counts, 2, TEST_BUFFER);
            PRINT("buffer empty count=%d  full count=%d!!!!!\n\n", buffer_empty_count, buffer_full_count);
        }
        before = now;
        rt_thread_mdelay(10);
    }
}

void test_thread_entry(void *parameter)
{
    LOG_D("TEST", "%s tick=%d", __func__, rt_tick_get());
    uint8_t mode = test_mode_get();
    if (mode) {
        test_result = 0;
        rt_thread_mdelay(2000);
        lcd_show_empty();
        switch (mode) {
        case TEST_MACHINE:
            api_test_mode_machine_aging();
            break;
        case TEST_FEEDER:
            api_test_mode_feeder_aging();
            break;
        case TEST_BLDC:
            api_test_mode_bldc_aging();
            break;
        case TEST_INSERT:
            api_test_mode_fila_insert_aging();
            break;
        case TEST_RFID:
            api_test_mode_rfid_aging();
            break;
        case TEST_RFID2:
            api_test_mode_rfid_aging2();
            break;
        case TEST_MOTOR_LIFE1:
            api_test_mode_motor_life1_aging();
            break;
        case TEST_MOTOR_LIFE2:
            api_test_mode_motor_life2_aging();
            break;
        case TEST_MOTOR_LIFE3:
            api_test_mode_motor_life3_aging();
            break;
        case TEST_BLDC_LIFE:
            api_test_mode_bldc_life_aging();
            break;
        case TEST_RFID_LOOP:
            api_test_mode_rfid_loop();
            break;
        case TEST_PRELOAD:
            api_test_mode_preload_aging();
            break;
        case TEST_EMC:
            api_test_mode_hard_emc_aging();
            break;
        case TEST_PTC:
            api_test_mode_hard_ptc_aging();
            break;
        case TEST_LCD:
            api_test_mode_hard_lcd_aging();
            break;
        case TEST_DRY:
            api_test_mode_dry_aging();
            break;
        case TEST_HUB:
            api_test_mode_hub_aging(500);
            break;
        case TEST_FAN:
            api_test_mode_fan_aging();
            break;
        case TEST_RFID_WRITE:
            api_test_mode_rfid_write_aging();
            break;
        case TEST_FILA_MGR:
            api_test_mode_fila_mgr_aging();
            break;
        case TEST_FAN2:
            api_test_mode_fan2_aging();
            break;
        case TEST_BUFFER:
            api_test_mode_buffer_aging();
            break;
        }
    }
    LOG_D("TEST", "%s tick=%d end", __func__, rt_tick_get());
    while (1) {
        rt_thread_mdelay(100);
    }
}

void api_test_thread_init(void)
{
    rt_timer_init(&test_timer, "test_timer", test_timer_run, RT_NULL, rt_tick_from_millisecond(100),
                  RT_TIMER_FLAG_PERIODIC | RT_TIMER_FLAG_SOFT_TIMER);
    rt_thread_init(&test_thread, "test", test_thread_entry, RT_NULL, test_stack, sizeof test_stack, 8, 10);
    rt_thread_startup(&test_thread);
    test_settings_load();
}

void test_rfid_speed(uint8_t slot, uint8_t speed)
{
    if (slot >= SLOTS) {
        return;
    }
    uint8_t turns = 0;
    rt_tick_t turn_start = 0;

    feeder_backward(slot, speed);
    rt_tick_t start = rt_tick_get();
    while (rt_tick_get() - start < 40000) {
        if (tag_find(slot, 1) == 0) {
            if (turns == 0) {
                turns++;
                turn_start = rt_tick_get();
                rt_thread_mdelay(1000);
            } else {
                log_printf(0, "speed=%d,use %dms\n", speed, rt_tick_get() - turn_start);
                rt_thread_mdelay(1000);
                break;
            }
        }
    }
    feeder_stop(slot);
}

int test_set(int argc, char **argv)
{
    if (argc > 2) {
        if (strcmp(argv[1], "set_ch") == 0) {
            test_settings_load();
            uint32_t slot = atoi(argv[2]);
            if ((slot >= 1 && slot <= SLOTS) || slot == 0xff) {
                if (settings.slot != slot) {
                    test_slot = slot - 1;
                    is_slot_changed = 1;
                    settings.slot = slot;
                    test_settings_save();
                }
                if (slot == 0xff) {
                    log_printf(0, "set motor agine channel to all\n");
                } else {
                    log_printf(0, "set motor agine channel to CH%d\n", slot);
                }
                return 0;
            }
        } else if (strcmp(argv[1], "set_cnt") == 0) {
            test_settings_load();
            uint32_t count = atoi(argv[2]);
            if (count >= 1 && count <= 100000) {
                if (settings.count != count) {
                    is_slot_changed = 1;
                    settings.count = count;
                    test_settings_save();
                }
                log_printf(0, "set agine count to %d\n", count);
                return 0;
            }
        } else if (strcmp(argv[1], "set_mode") == 0) {
            int new_mode = atoi(argv[2]);
            uint8_t mode = settings.mode;
            log_printf(0, "set test mode %d to %d\n", mode, new_mode);
            if (mode != new_mode) {
                test_mode_set(new_mode);
            }
            return 0;
        } else if (strcmp(argv[1], "rfid_speed") == 0) {
            int slot = atoi(argv[2]);
            int speed = atoi(argv[3]);
            if (speed >= 30 && speed <= 255) {
                test_rfid_speed(slot, speed);
            }
            return 0;
        }
    }
    log_printf(0, "Usage: \n");
    log_printf(0, "test_set set_ch [ch:1~4,255]\n");
    log_printf(0, "test_set set_cnt [cnt:0~100000]\n");
    log_printf(0, "test_set set_mode [mode]\n");
    return 0;
}
CONSOLE_COMMAND(test_set, "test_set [option]");
