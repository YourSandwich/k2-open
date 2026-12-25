/* cfs0 app: a command frame of the host's to the function that does it. Most commands name their slot by a bit mask;
 * a command of the wrong length, for no slot or with an unknown number is answered with status 1. */
#include "app_l3up.h"

#define ADDR_ALL 0xea
#define ADDR_ALL_2 0xeb
#define STATUS_REFUSED 1
#define STATUS_NO_CHANGE 3
#define DB_KEY_MODE 6
#define RESET_DELAY_MS 100
#define SERIAL_PREFIX "153"

/* The first 21 by the names the host's box module gives them (klipper/modules/box_wrapper.py), the rest are ours. */
enum {
    CMD_CREATE_CONNECT = 0x01,
    CMD_GET_RFID = 0x02,
    CMD_GET_REMAIN_LEN = 0x03,
    CMD_SET_BOX_MODE = 0x04,
    CMD_GET_BUFFER_STATE = 0x05,
    CMD_CTRL_MATERIAL_MOTOR = 0x06,
    CMD_CTRL_CONNECTION_MOTOR = 0x07,
    CMD_GET_FILAMENT_SENSOR = 0x08,
    CMD_SET_MOTOR_SPEED = 0x09,
    CMD_GET_BOX_STATE = 0x0a,
    CMD_LED = 0x0b,
    CMD_MODE_GET = 0x0c,
    CMD_SET_PRE_LOADING = 0x0d,
    CMD_MEASURING_WHEEL = 0x0e,
    CMD_TIGHTEN_UP_ENABLE = 0x0f,
    CMD_EXTRUDE_PROCESS = 0x10,
    CMD_RETRUDE_PROCESS = 0x11,
    CMD_FEED = 0x12,
    CMD_EXTRUDE_PROCESS_MODEL2 = 0x13,
    CMD_GET_VERSION_SN = 0x14,
    CMD_GET_HARDWARE_STATUS = 0x15,
    CMD_OUTPUT_B0 = 0x30,
    CMD_MODE_SET = 0x50,
    CMD_LOG_PEER = 0x51,
    CMD_CLIMATE_GET = 0x52,
    CMD_CLIMATE = 0x53,
    CMD_ECHO = 0x55,
    CMD_RESET = 0x56,
    CMD_UID = 0x5b,
    CMD_RFID_KEY = 0x5c,
    CMD_SELF_TEST = 0x5d
};

static void status_reply(uint8_t command, uint8_t status)
{
    reply_frame_send(command, status, NULL, 0);
}

/* To address 0xea nobody answers; to 0xeb the box answers under that address. */
static void status_reply_as_asked(uint8_t asked, uint8_t command, uint8_t status, uint8_t own)
{
    if (asked == ADDR_ALL)
        return;
    if (asked == ADDR_ALL_2)
        *g_rs485_addr = ADDR_ALL_2;
    status_reply(command, status);
    *g_rs485_addr = own;
}

static void serial_report(void)
{
    uint32_t size = sizeof SERIAL_PREFIX - 1 + SERIAL_BYTES;
    uint8_t *text = malloc(size);

    text[0] = SERIAL_PREFIX[0];
    text[1] = SERIAL_PREFIX[1];
    text[2] = SERIAL_PREFIX[2];
    __aeabi_memcpy(&text[3], g_serial, SERIAL_BYTES);
    reply_frame_send(CMD_GET_VERSION_SN, 0, text, (int)size);
    free(text);
}

/* A new mode takes effect by the reset that follows it. */
static void mode_command(const uint8_t *frame)
{
    const uint8_t *stored = database_get_value(DB_KEY_MODE);
    uint8_t mode = *stored;
    uint8_t own = *g_rs485_addr;

    if (frame[RX_DATA] == mode) {
        status_reply_as_asked(frame[RX_ADDR], CMD_MODE_SET, STATUS_NO_CHANGE, own);
        return;
    }
    database_set_value(DB_KEY_MODE, &frame[RX_DATA], 1);
    database_save();
    status_reply_as_asked(frame[RX_ADDR], CMD_MODE_SET, 0, own);
    rt_thread_mdelay(RESET_DELAY_MS);
    rt_hw_cpu_reset();
}

static void climate_report(void)
{
    uint8_t climate[4] = {(uint8_t)g_box.temperature, g_box.humidity};

    reply_frame_send(CMD_CLIMATE, 0, climate, 2);
}

/* The length a frame of the command must state, 0 for a number no command has. */
static uint8_t command_length(uint8_t command)
{
    switch (command) {
    case CMD_CREATE_CONNECT:
    case CMD_GET_BUFFER_STATE:
    case CMD_GET_BOX_STATE:
    case CMD_MODE_GET:
    case CMD_GET_VERSION_SN:
    case CMD_GET_HARDWARE_STATUS:
    case CMD_CLIMATE_GET:
    case CMD_RESET:
    case CMD_UID:
    case CMD_SELF_TEST:
        return 3;
    case CMD_GET_RFID:
    case CMD_GET_REMAIN_LEN:
    case CMD_CTRL_CONNECTION_MOTOR:
    case CMD_GET_FILAMENT_SENSOR:
    case CMD_MEASURING_WHEEL:
    case CMD_TIGHTEN_UP_ENABLE:
    case CMD_EXTRUDE_PROCESS_MODEL2:
    case CMD_OUTPUT_B0:
    case CMD_MODE_SET:
    case CMD_LOG_PEER:
    case CMD_ECHO:
        return 4;
    case CMD_SET_BOX_MODE:
    case CMD_CTRL_MATERIAL_MOTOR:
    case CMD_SET_MOTOR_SPEED:
    case CMD_LED:
    case CMD_SET_PRE_LOADING:
    case CMD_RETRUDE_PROCESS:
    case CMD_CLIMATE:
        return 5;
    case CMD_EXTRUDE_PROCESS:
        return 6;
    case CMD_FEED:
        return 8;
    case CMD_RFID_KEY:
        return 19;
    default:
        return 0;
    }
}

/* The slot a command works on goes to *index by its mask; only some take mask 0 for "no slot" (index 4). For command 6
 * stock never sets the mask: it reads r7, where the receive machine left the tick of the frame's last byte
 * (notes/issues/cfs_firmware.md). 1 when the command names no slot. */
static int slot_refused(const uint8_t *frame, uint32_t last_byte_tick)
{
    uint8_t mask = frame[RX_DATA];

    switch (frame[RX_CMD]) {
    case CMD_SET_BOX_MODE:
    case CMD_RETRUDE_PROCESS:
        return slot_mask_index(mask, &g_slot_sel.index, 0);
    case CMD_CTRL_MATERIAL_MOTOR:
        return slot_mask_index(last_byte_tick, &g_slot_sel.fed, 1);
    case CMD_LED:
        return slot_mask_index(mask, &g_slot_sel.fed, 1);
    case CMD_EXTRUDE_PROCESS:
    case CMD_FEED:
    case CMD_EXTRUDE_PROCESS_MODEL2:
        return slot_mask_index(mask, &g_slot_sel.index, 1);
    default:
        return 0;
    }
}

static void command_run(const uint8_t *frame)
{
    const uint8_t *data = &frame[RX_DATA];

    switch (frame[RX_CMD]) {
    case CMD_CREATE_CONNECT:
        status_reply(CMD_CREATE_CONNECT, 0);
        led_idle_show();
        break;
    case CMD_GET_RFID:
        slot_tags_report(data[0]);
        break;
    case CMD_GET_REMAIN_LEN:
        slot_percent_report(data[0]);
        break;
    case CMD_SET_BOX_MODE:
        buffer_command(data[1]);
        break;
    case CMD_GET_BUFFER_STATE:
        buffer_report();
        break;
    case CMD_CTRL_MATERIAL_MOTOR:
        slot_output_command(g_slot_sel.fed, data[1]);
        break;
    case CMD_CTRL_CONNECTION_MOTOR:
        hub_command(data[0]);
        break;
    case CMD_GET_FILAMENT_SENSOR:
        inputs_report(data[0]);
        break;
    case CMD_SET_MOTOR_SPEED:
        speed_command(frame);
        break;
    case CMD_GET_BOX_STATE:
        status_report();
        break;
    case CMD_LED:
        led_command(data[1]);
        break;
    case CMD_MODE_GET:
        mode_report();
        break;
    case CMD_SET_PRE_LOADING:
        preload_command(data);
        break;
    case CMD_MEASURING_WHEEL:
        wheel_command(data[0]);
        break;
    case CMD_TIGHTEN_UP_ENABLE:
        if (data[0] > 1) {
            status_reply(CMD_TIGHTEN_UP_ENABLE, STATUS_REFUSED);
        } else {
            g_box.tighten = data[0];
            status_reply(CMD_TIGHTEN_UP_ENABLE, 0);
        }
        break;
    case CMD_EXTRUDE_PROCESS:
        cmd_feed_process_2(g_slot_sel.index, data[1], data[2]);
        break;
    case CMD_RETRUDE_PROCESS:
        if (data[1] == 1)
            rfid_mgr_fila_back(g_slot_sel.index);
        retrude_command(g_slot_sel.index, data[1]);
        break;
    case CMD_FEED:
        cmd_feed_process_3(g_slot_sel.index, data[1], data[2], (uint16_t)(data[3] << 8 | data[4]));
        break;
    case CMD_EXTRUDE_PROCESS_MODEL2:
        extrude_model2_command(g_slot_sel.index);
        break;
    case CMD_GET_VERSION_SN:
        serial_report();
        break;
    case CMD_GET_HARDWARE_STATUS:
        init_flags_report();
        break;
    case CMD_OUTPUT_B0:
        output_b0_command(data[0]);
        break;
    case CMD_MODE_SET:
        mode_command(frame);
        break;
    case CMD_LOG_PEER:
        if (frame[RX_ADDR] == ADDR_ALL_2)
            g_slot_sel.to_uart = data[0];
        break;
    case CMD_CLIMATE_GET:
        climate_report();
        break;
    case CMD_CLIMATE:
        g_test_state.host_temp = (int8_t)data[0];
        g_test_state.host_hum = data[1];
        break;
    case CMD_ECHO:
        echo_next(data[0]);
        break;
    case CMD_RESET:
        status_reply(CMD_RESET, 0);
        rt_thread_mdelay(RESET_DELAY_MS);
        rt_hw_cpu_reset();
        break;
    case CMD_UID:
        uid_report();
        break;
    case CMD_RFID_KEY:
        rfid_key_report(data);
        break;
    case CMD_SELF_TEST:
        main_pcb_test_mode();
        break;
    }
}

void command_dispatch(const uint8_t *frame, uint32_t last_byte_tick)
{
    uint8_t command = frame[RX_CMD];

    g_last_command = command;
    g_cmd_flags.frame = 1;
    g_box.connected = 1;
    rt_sem_release(&g_heartbeat_sem);
    rt_kprintf("get cmd 0x%x\n", command);

    uint8_t length = command_length(command);
    if (length == 0) {
        if (frame[RX_ADDR] != ADDR_ALL)
            status_reply(command, STATUS_REFUSED);
    } else {
        /* Stock names 0x52 when a climate frame (0x53) is too short or too long. */
        uint8_t named = command == CMD_CLIMATE ? CMD_CLIMATE_GET : command;
        if (command_length_wrong(named, frame[RX_LEN], length))
            return;
        if (slot_refused(frame, last_byte_tick)) {
            status_reply(command, STATUS_REFUSED);
            return;
        }
        command_run(frame);
    }
    if (g_slot_sel.at_01 != g_slot_sel.index)
        g_slot_sel.at_01 = g_slot_sel.index;
}
