/* CFS Pro main board: the thread "comm", which reads both buses and answers the box's commands, 0x0800b240-0x0800c2b7
 * of cfs6_236. GPLv3. */
#include <stdio.h>
#include "app.h"
#include "box.h"
#include "bus.h"
#include "screen.h"
#include "tag.h"

#define SERIAL_AT 0x0803F800
#define CHIP_ID ((const uint32_t *)0x1FFFF7E8)
#define DEVICE_CFS_PRO 10
#define PRELOAD_LIMIT 180000
#define FEED_LIMIT 20000
#define MOVE_LIMIT 40000
#define RUN_LIMIT 10000

enum answer { DONE, WRONG_VALUE, BOX_BUSY = 3, FEED_FAILED = 12, HAS_FAULTS = 48, PRELOAD_TIMEOUT = 35 };

/* What the motor thread reports as finished. */
enum { MOVE_NONE, MOVE_BACK, MOVE_BACK_LONG, MOVE_FEED, MOVE_FEED_LONG, MOVE_RUN, MOVE_ABORT, MOVE_PRELOAD };

static struct rt_messagequeue comm_mq;
static uint8_t comm_bus;
static struct rt_thread comm_thread;
static uint8_t comm_thread_stack[2048];
static uint8_t feed_error;
static uint8_t preload_wait;
static rt_tick_t preload_since;
static uint8_t move_runs;
ALIGN(RT_ALIGN_SIZE) static uint8_t comm_mq_pool[512];
static rt_tick_t move_since;
static rt_tick_t move_limit;

uint8_t slot_is_preloading(uint8_t ch)
{
    uint8_t slot = box_preload_slot_get();

    return preload_waits ? slot == ch : 0;
}

uint8_t slots_worn_out(void)
{
    uint8_t loaded = box_loaded_get();
    uint8_t worn = 0;

    for (uint8_t i = 0; i < SLOTS; i++) {
        if (tag_worn_out(i))
            worn |= 1 << i;
    }
    return worn & loaded;
}

void answer(uint8_t command, uint8_t status, const uint8_t *data, uint8_t length)
{
    if (comm_bus == BUS_CAN)
        canbus_send(bus_address(), command, status, data, length);
    else
        rs485_reply(command, status, data, length);
}

static void comm_thread_entry(void *parameter)
{
    struct motor_message message;
    uint8_t slot;
    int error;

    rs485_init();
    canbus_init();
    for (;;) {
        rt_thread_mdelay(1);
        if (box_mode_get() == BOX_IDLE)
            box_online_wait(1);
        rs485_poll();
        canbus_poll();
        error = rt_mq_recv(&comm_mq, &message, sizeof(message), 0);
        if (error == RT_EOK) {
            move_runs = 0;
            if (message.kind == MOVE_BACK || message.kind == MOVE_BACK_LONG) {
                answer(0x11, message.result, NULL, 0);
                if (message.result == 0)
                    box_mode_set(BOX_IDLE);
                else if (message.ch < SLOTS)
                    box_error_set(message.ch, message.result);
            } else if (message.kind == MOVE_FEED) {
                answer(0x10, message.result, NULL, 0);
                if (message.result != 0) {
                    if (message.ch < SLOTS)
                        box_error_set(message.ch, message.result);
                }
            } else if (message.kind == MOVE_ABORT) {
                answer(0x10, DONE, NULL, 0);
                if (message.result != 0) {
                    if (message.ch < SLOTS)
                        box_error_set(message.ch, message.result);
                }
            } else if (message.kind == MOVE_RUN) {
                answer(0x10, DONE, NULL, 0);
                if (message.result == 0)
                    box_mode_set(BOX_IDLE);
            } else if (message.kind == MOVE_FEED_LONG) {
                if (message.result != 0) {
                    feed_error = FEED_FAILED;
                    if (message.ch < SLOTS)
                        box_error_set(message.ch, FEED_FAILED);
                }
            } else if (message.kind == MOVE_PRELOAD) {
                answer(0x0D, DONE, NULL, 0);
            }
        }
        if (preload_wait) {
            if (preload_done(&slot)) {
                answer(0x0D, slot, NULL, 0);
                preload_wait = 0;
                preload_done_clear();
            } else if (tick_elapsed(rt_tick_get(), preload_since, rt_tick_from_millisecond(PRELOAD_LIMIT))) {
                answer(0x0D, PRELOAD_TIMEOUT, NULL, 0);
                preload_wait = 0;
                preload_done_clear();
            }
        }
        if (move_runs && tick_elapsed(rt_tick_get(), move_since, move_limit))
            move_runs = 0;
    }
}

int answer_short(uint8_t command)
{
    answer(command, WRONG_VALUE, NULL, 0);
    return 1;
}

/* 0xA0: gives the box with this chip id its address. */
void command_address_set(const uint8_t *data, uint8_t length)
{
    uint8_t reply[16] = {0};

    reply[0] = DEVICE_CFS_PRO;
    reply[1] = 0;
    box_chip_id(&reply[2]);
    if (memcmp(&data[1], &reply[2], 12) == 0) {
        bus_address_set(data[0]);
        answer(0xA0, DONE, reply, 14);
    }
}

/* 0xA1: every box in the range of addresses answers after a time that its chip id and the clock decide. */
void command_address_find(const uint8_t *data, uint8_t length)
{
    uint8_t address = bus_address();
    uint32_t mix;

    if (address < data[0] || address > data[1])
        return;
    mix = CHIP_ID[1] << 1 ^ CHIP_ID[2] << 7 ^ CHIP_ID[0];
    mix ^= data[0] << 8 | data[1] | address << 24;
    mix ^= rt_tick_get() >> 3;
    mix ^= mix >> 16;
    mix *= 0x7FEB352D;
    mix ^= mix >> 15;
    mix *= 0x846CA68B;
    mix ^= mix >> 16;
    rt_thread_mdelay(mix % 1000);

    uint8_t reply[16] = {0};

    reply[0] = DEVICE_CFS_PRO;
    reply[1] = 0;
    box_chip_id(&reply[2]);
    answer(0xA1, DONE, reply, 14);
}

void command_online(uint8_t address)
{
    uint8_t reply[16] = {0};

    if (bus_address() == address) {
        reply[0] = DEVICE_CFS_PRO;
        reply[1] = 0;
        box_chip_id(&reply[2]);
        answer(0xA2, DONE, reply, 14);
    }
}

void command_address_get(uint8_t address)
{
    uint8_t reply[16] = {0};

    if (bus_address() == address) {
        reply[0] = DEVICE_CFS_PRO;
        reply[1] = 0;
        box_chip_id(&reply[2]);
        answer(0xA3, DONE, reply, 14);
    }
}

void comm_thread_init(void)
{
    rt_mq_init(&comm_mq, "comm_mq", comm_mq_pool, 16, sizeof(comm_mq_pool), RT_IPC_FLAG_FIFO);
    rt_thread_init(&comm_thread, "comm", comm_thread_entry, NULL, comm_thread_stack, sizeof(comm_thread_stack), 2, 10);
    rt_thread_startup(&comm_thread);
}

void comm_mq_empty(void)
{
    struct motor_message message;

    while (rt_mq_recv(&comm_mq, &message, sizeof(message), 0) == RT_EOK)
        ;
}

void command_direction(const uint8_t *data, uint8_t length)
{
    uint8_t slots, back;

    if (length < 5 && answer_short(0x17))
        return;
    slots = data[0];
    back = data[1] == 0;
    for (uint8_t i = 0; i < SLOTS; i++) {
        if (slots >> i & 1)
            motor_direction(i, back);
    }
    answer(0x17, DONE, NULL, 0);
}

void command_preload(const uint8_t *data, uint8_t length)
{
    uint8_t slots, action, slot;

    if (length < 5 && answer_short(0x0D))
        return;
    slots = data[0] & 0x0F;
    action = data[1];
    slot = box_slot(data[0]);
    if (action <= 1) {
        box_preload_enable(slots ? slots : 0x0F, action);
        answer(0x0D, DONE, NULL, 0);
    } else if (action == 2) {
        if (slots == 0)
            return;
        preload_done_clear();
        box_preload_wanted_set(slots);
        preload_wait = 1;
        preload_since = rt_tick_get();
    } else if (action == 3 && slot < SLOTS) {
        api_motor_send(&comm_mq, MOVE_PRELOAD, slot, 12);
    }
}

void command_power(const uint8_t *data, uint8_t length)
{
    if (length < 4 && answer_short(0x0F))
        return;
    box_power_set(data[0]);
    answer(0x0F, DONE, NULL, 0);
}

void command_screen(const uint8_t *data, uint8_t length)
{
    uint8_t on;

    if (length < 4 && answer_short(0x16))
        return;
    on = data[0];
    answer(0x16, DONE, NULL, 0);
    lcd_on(on);
}

void command_dry(const uint8_t *data, uint8_t length)
{
    uint8_t chambers, mode, temperature, humidity;
    uint16_t minutes;

    if (length < 9 && answer_short(0x18))
        return;
    chambers = data[0];
    mode = data[1];
    temperature = data[2];
    humidity = data[3];
    minutes = (data[4] << 8) + data[5];
    if (chambers & 1)
        api_dry_send(0, mode, temperature, humidity, minutes);
    if (chambers & 2)
        api_dry_send(1, mode, temperature, humidity, minutes);
    answer(0x18, DONE, NULL, 0);
}

void command_dry_status(const uint8_t *data, uint8_t length)
{
    if (length < 4 && answer_short(0x19))
        return;

    uint8_t reply[6] = {0};

    reply[0] = data[0];
    if (data[0] & 1)
        api_dry_status(0, &reply[1]);
    else if (data[0] & 2)
        api_dry_status(1, &reply[1]);
    answer(0x19, DONE, reply, sizeof(reply));
}

void command_reset(const uint8_t *data, uint8_t length)
{
    answer(0x56, DONE, NULL, 0);
    rt_thread_mdelay(100);
    rt_hw_cpu_reset();
}

void command_loader_to_app(const uint8_t *data, uint8_t length)
{
    if (length < 4 && answer_short(0x0B))
        return;
    if (data[0] == 0)
        rt_hw_cpu_reset();
}

void command_echo(const uint8_t *data, uint8_t length)
{
    uint8_t reply[4];

    if (length < 4 && answer_short(0x55))
        return;
    reply[0] = data[0] + 1;
    answer(0x55, DONE, reply, 1);
}

void command_test_mode(const uint8_t *data, uint8_t length)
{
    uint8_t mode;

    if (length < 4 && answer_short(0x50))
        return;
    mode = data[0];
    answer(0x50, DONE, NULL, 0);
    test_mode_set(mode);
}

void command_test_box(const uint8_t *data, uint8_t length)
{
    if (length < 4)
        return;
    box_test_set(data[0]);
    answer(0x51, DONE, NULL, 0);
}

void command_test_value(const uint8_t *data, uint8_t length)
{
    if (length < 8 && answer_short(0x57))
        return;
    if (test_value_set(data, length) == 0)
        answer(0x57, DONE, NULL, 0);
}

void command_chip_id(const uint8_t *data, uint8_t length)
{
    uint32_t low = CHIP_ID[0];
    uint32_t high = CHIP_ID[1] & CHIP_ID[2];
    uint8_t reply[8];

    memcpy(&reply[0], &low, 4);
    memcpy(&reply[4], &high, 4);
    answer(0x5B, DONE, reply, sizeof(reply));
}

void command_key(const uint8_t *data, uint8_t length)
{
    if (length < 19 && answer_short(0x5C))
        return;

    uint8_t key[16] = {0};

    rfid_key_write(data);
    rfid_key_read(key);
    answer(0x5C, DONE, key, sizeof(key));
}

/* 0x5E: the factory's hand on pins, converter and version. */
void command_board_test(const uint8_t *data, uint8_t length)
{
    uint8_t what = data[0], pin = data[1], level = data[2];
    uint8_t reply[3] = {what, pin, level};

    switch (what) {
    case 0:
        box_mode_set(BOX_IDLE);
        answer(0x5E, DONE, reply, sizeof(reply));
        break;
    case 1:
        box_mode_set(BOX_UPDATE);
        answer(0x5E, DONE, reply, sizeof(reply));
        break;
    case 2:
        rt_pin_mode(pin, PIN_INPUT);
        rt_thread_mdelay(10);
        reply[2] = rt_pin_read(pin) != 0;
        answer(0x5E, DONE, reply, sizeof(reply));
        break;
    case 3:
        rt_pin_mode(pin, PIN_OUTPUT);
        rt_pin_write(pin, level != 0);
        reply[2] = level;
        answer(0x5E, DONE, reply, sizeof(reply));
        break;
    case 10: {
        uint8_t values[9];

        values[0] = what;
        for (uint8_t i = 0; i < SLOTS; i++) {
            uint16_t value = hub_det_adc(i);

            values[1 + 2 * i] = value >> 8;
            values[2 + 2 * i] = value;
        }
        answer(0x5E, DONE, values, sizeof(values));
        break;
    }
    case 11:
        box_test_set(1);
        log_printf(0, "\n\n");
        printf("\n\n");
        for (uint8_t i = 0; i < SLOTS; i++) {
            uint16_t value = hub_det_adc(i);
            float volt = value * 3.3f / 4096;
            int whole = volt;
            int cents = (int)(volt * 100) % 100;

            log_printf(0, "CH%d:val=%d volt=%d.%02d\n", i + 1, value, whole, cents);
            printf("CH%d:val=%d volt=%d.%02d\n", i + 1, value, whole, cents);
        }
        box_test_set(0);
        break;
    case 200:
        memcpy(&reply[1], "31", 2);
        answer(0x5E, DONE, reply, sizeof(reply));
        break;
    case 201:
        box_test_set(1);
        log_printf(0, "\nVersion:%d.%d.%d %s %s %s\r\n", 2, 3, 6, "gd32f303xc", __DATE__, __TIME__);
        printf("\nVersion:%d.%d.%d %s %s %s\r\n", 2, 3, 6, "gd32f303xc", __DATE__, __TIME__);
        box_test_set(0);
        break;
    }
}

static inline __attribute__((always_inline)) void float_bytes(float value, uint8_t *out)
{
    union {
        float value;
        uint8_t bytes[4];
    } bits = {value};

    out[0] = bits.bytes[3];
    out[1] = bits.bytes[2];
    out[2] = bits.bytes[1];
    out[3] = bits.bytes[0];
}

static inline __attribute__((always_inline)) void answer_busy(uint8_t command, uint8_t mode)
{
    uint8_t reply = mode;

    answer(command, BOX_BUSY, &reply, 1);
}

static inline __attribute__((always_inline)) void move_start(uint32_t limit)
{
    move_runs = 1;
    move_since = rt_tick_get();
    move_limit = limit;
    comm_mq_empty();
}

static void command_tags(const uint8_t *data, uint8_t length)
{
    static uint8_t text[192];
    uint8_t slots, at = 0;

    if (length < 4 && answer_short(0x02))
        return;
    slots = data[0];
    for (uint8_t i = 0; i < SLOTS; i++) {
        uint8_t *out, count;

        if (!(slots >> i & 1))
            continue;
        text[at] = 'A' + i;
        text[at + 1] = ':';
        out = &text[at + 2];
        if (slot_is_preloading(i)) {
            memcpy(out, "busy", 4);
            count = 4;
        } else {
            uint8_t worn = slots_worn_out();
            uint8_t loaded = box_loaded_get();
            uint8_t bit = 1 << i;

            if (loaded & bit) {
                count = worn & bit ? 0 : tag_data(i, out);
                if (count == 0) {
                    memcpy(out, "unknown", 7);
                    count = 7;
                }
            } else {
                memcpy(out, "none", 4);
                count = 4;
            }
        }
        at += count;
        text[(uint8_t)(at + 2)] = ';';
        at += 3;
    }
    answer(0x02, DONE, text, at);
}

static void command_percent(const uint8_t *data, uint8_t length)
{
    uint8_t slots, worn, percent[SLOTS];

    if (length < 4 && answer_short(0x03))
        return;
    slots = data[0];
    worn = slots_worn_out();
    for (uint8_t i = 0; i < SLOTS; i++) {
        percent[i] = 0xFF;
        if (slots >> i & 1 && !slot_is_preloading(i) && box_loaded_get() >> i & 1 && !(worn >> i & 1))
            percent[i] = tag_percent(i);
    }
    answer(0x03, DONE, percent, sizeof(percent));
}

static void command_print(const uint8_t *data, uint8_t length)
{
    uint8_t slots, action, mode, slot, now;

    if (length < 5 && answer_short(0x04))
        return;
    now = 0;
    action = data[1];
    slots = data[0];
    mode = box_mode_get();
    if (action == 1) {
        if (mode != BOX_PRELOAD) {
            box_mode_set(BOX_IDLE);
            if (mode == BOX_FEED)
                tag_track_stop(box_feed_slot_get());
        }
        box_printing_set(0);
        box_error_set(0, 0);
        answer(0x04, DONE, NULL, 0);
    } else if (action == 0) {
        if (mode == BOX_IDLE || mode == BOX_FEED || mode == BOX_MOVE) {
            slot = box_slot(slots);
            if (slot >= SLOTS) {
                answer(0x04, WRONG_VALUE, NULL, 0);
                return;
            }
            if (mode == BOX_IDLE)
                api_motor_send(NULL, MOVE_NONE, slot, 6);
            box_mode_set(BOX_FEED);
            box_feed_slot_set(slot);
            box_printing_set(1);
            answer(0x04, DONE, NULL, 0);
            tag_track_start(slot);
        } else {
            now = mode;
            answer(0x04, BOX_BUSY, &now, 1);
        }
    } else if (action == 4) {
        box_error_set(box_slot(slots), 3);
        answer(0x04, DONE, NULL, 0);
    } else {
        answer(0x04, WRONG_VALUE, NULL, 0);
    }
}

static void command_buffer(const uint8_t *data, uint8_t length)
{
    uint8_t reply = 0;

    reply = buffer_get();
    answer(0x05, DONE, &reply, 1);
}

static void command_loaded(const uint8_t *data, uint8_t length)
{
    if (length >= 4 || !answer_short(0x08)) {
        uint8_t reply = 0;

        if (data[0] == 0)
            reply = box_loaded_get();
        else
            reply = hub_det_get();
        answer(0x08, DONE, &reply, 1);
    }
}

static void command_status(const uint8_t *data, uint8_t length)
{
    uint8_t reply[13] = {0};
    uint8_t error = box_error_code();
    uint8_t mode = box_mode_get();

    if ((error == 0 || mode == BOX_IDLE) && box_fault_get(reply)) {
        answer(0x0A, HAS_FAULTS, reply, 4);
        box_fault_set(0x0F, 0);
        return;
    }
    dry_mcu_temperature(&reply[0]);
    reply[2] = 0;
    reply[3] = mode;
    reply[4] = hub_det_get();
    reply[5] = slots_worn_out();
    reply[6] = 0;
    if (heat_ac_connected())
        reply[6] = 1;
    if (dry_door_open(0))
        reply[6] |= 4;
    if (dry_door_open(1))
        reply[6] |= 8;
    dry_air(0, &reply[7]);
    reply[9] = dry_state(0);
    dry_air(1, &reply[10]);
    reply[12] = dry_state(1);
    answer(0x0A, error, reply, sizeof(reply));
}

static void command_mode(const uint8_t *data, uint8_t length)
{
    uint8_t reply = 0;

    reply = box_mode_get();
    answer(0x0C, DONE, &reply, 1);
}

static void command_odometer(const uint8_t *data, uint8_t length)
{
    if (length < 4 && answer_short(0x0E))
        return;
    if (data[0] == 0) {
        motor_odom_reset(0);
        answer(0x0E, DONE, NULL, 0);
    } else {
        uint8_t reply[4] = {0};

        float_bytes(motor_odom_get(0), reply);
        answer(0x0E, DONE, reply, sizeof(reply));
    }
}

static void command_feed(const uint8_t *data, uint8_t length)
{
    uint8_t mode, slot, ms;

    if (length < 6 && answer_short(0x10))
        return;
    mode = box_mode_get();
    slot = box_slot(data[0]);
    if (slot >= SLOTS) {
        answer(0x10, WRONG_VALUE, NULL, 0);
        return;
    }
    switch (data[1]) {
    case 0:
        if (mode == BOX_IDLE || mode == BOX_MOVE) {
            move_start(FEED_LIMIT);
            box_abort_set(0);
            api_motor_send(&comm_mq, MOVE_FEED, slot, 4);
            box_feed_slot_set(slot);
            box_mode_set(BOX_MOVE);
        } else {
            answer_busy(0x10, mode);
        }
        break;
    case 4:
        if (mode == BOX_PRELOAD) {
            answer_busy(0x10, mode);
            return;
        }
        if (move_runs) {
            answer_busy(0x10, mode);
            return;
        }
        move_start(MOVE_LIMIT);
        box_abort_set(0);
        feed_error = 0;
        api_motor_send_run(&comm_mq, MOVE_FEED_LONG, slot, 1, 180, 3000);
        answer(0x10, DONE, NULL, 0);
        box_feed_slot_set(slot);
        box_mode_set(BOX_MOVE);
        break;
    case 5: {
        uint8_t reply[4] = {0};

        float_bytes(motor_odom_get(slot), reply);
        answer(0x10, feed_error, reply, sizeof(reply));
        break;
    }
    case 6:
        box_abort_set(1);
        api_motor_send(&comm_mq, MOVE_ABORT, slot, 5);
        move_runs = 0;
        break;
    case 7:
        if (mode == BOX_PRELOAD || move_runs) {
            answer_busy(0x10, mode);
            return;
        }
        ms = data[2];
        move_start(RUN_LIMIT);
        box_abort_set(0);
        api_motor_send_run(&comm_mq, MOVE_RUN, slot, 1, 80, ms);
        break;
    }
}

static void command_back(const uint8_t *data, uint8_t length)
{
    uint8_t mode, slot;

    if (length < 5 && answer_short(0x11))
        return;
    mode = box_mode_get();
    slot = box_slot(data[0]);
    if (slot >= SLOTS) {
        answer(0x11, WRONG_VALUE, NULL, 0);
        return;
    }
    if (mode == BOX_ERROR || mode == BOX_FEED) {
        answer_busy(0x11, mode);
        return;
    }
    switch (data[1]) {
    case 0:
        if (mode == BOX_IDLE || mode == BOX_MOVE) {
            comm_mq_empty();
            api_motor_send(&comm_mq, MOVE_BACK, slot, 8);
            box_feed_slot_set(slot);
            box_mode_set(BOX_MOVE);
        } else {
            answer_busy(0x11, mode);
        }
        break;
    case 1:
        if (mode == BOX_PRELOAD) {
            answer_busy(0x11, mode);
            return;
        }
        if (move_runs == 0) {
            move_start(MOVE_LIMIT);
            api_motor_send(&comm_mq, MOVE_BACK_LONG, slot, 9);
            box_feed_slot_set(slot);
            box_mode_set(BOX_MOVE);
        } else {
            answer_busy(0x11, mode);
        }
        break;
    }
}

/* 0x14: the version and the serial number, or 19 times 0xFF where none is written. */
static void command_version(const uint8_t *data, uint8_t length)
{
    uint8_t reply[35] = {0};
    uint32_t size;
    uint8_t count;

    reply[0] = '2';
    reply[1] = '3';
    reply[2] = '6';
    size = flash_read(SERIAL_AT);
    if (size < 4 || size > 32) {
        memset(&reply[3], 0xFF, 19);
        count = 19;
    } else {
        memcpy(&reply[3], (const uint8_t *)SERIAL_AT + 4, size);
        count = size;
    }
    answer(0x14, DONE, reply, count + 3);
}

static void command_flags(const uint8_t *data, uint8_t length)
{
    uint8_t reply[16] = {0};
    const uint8_t *flags = (const uint8_t *)&box_flags;

    for (uint8_t i = 0; i < 8; i++)
        reply[i] = (i + 1) << 4 | (flags[i] & 0x0F);
    answer(0x15, DONE, reply, sizeof(reply));
}

void box_command(uint8_t bus, uint8_t address, uint8_t command, const uint8_t *data, uint8_t length)
{
    comm_bus = bus;
    switch (command) {
    case 0x02:
        command_tags(data, length);
        break;
    case 0x03:
        command_percent(data, length);
        break;
    case 0x04:
        command_print(data, length);
        break;
    case 0x05:
        command_buffer(data, length);
        break;
    case 0x08:
        command_loaded(data, length);
        break;
    case 0x0A:
        command_status(data, length);
        box_online_mark();
        break;
    case 0x0B:
        if (address == 0xFF)
            command_loader_to_app(data, length);
        break;
    case 0x0C:
        command_mode(data, length);
        break;
    case 0x0D:
        command_preload(data, length);
        break;
    case 0x10:
        command_feed(data, length);
        break;
    case 0x11:
        command_back(data, length);
        break;
    case 0x0E:
        command_odometer(data, length);
        break;
    case 0x17:
        command_direction(data, length);
        break;
    case 0x14:
        command_version(data, length);
        break;
    case 0x15:
        command_flags(data, length);
        break;
    case 0x0F:
        command_power(data, length);
        break;
    case 0x16:
        command_screen(data, length);
        break;
    case 0x18:
        command_dry(data, length);
        break;
    case 0x19:
        command_dry_status(data, length);
        break;
    case 0x56:
        command_reset(data, length);
        break;
    case 0x55:
        command_echo(data, length);
        break;
    case 0xA0:
        if (length >= 16)
            command_address_set(data, length);
        break;
    case 0xA1:
        if (length >= 5)
            command_address_find(data, length);
        break;
    case 0xA2:
        if (length < 4)
            command_online(address);
        box_online_mark();
        break;
    case 0xA3:
        if (length < 4)
            command_address_get(address);
        box_online_mark();
        break;
    case 0x50:
        command_test_mode(data, length);
        break;
    case 0x51:
        command_test_box(data, length);
        break;
    case 0x57:
        command_test_value(data, length);
        break;
    case 0x5B:
        command_chip_id(data, length);
        break;
    case 0x5C:
        command_key(data, length);
        break;
    case 0x5D:
        main_pcb_test_mode();
        break;
    case 0x5E:
        command_board_test(data, length);
        break;
    }
}
