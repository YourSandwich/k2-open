/* cfs0 app: the short bus commands, each ending in reply_frame_send: the length check, the 0x52 request, the reports of
 * the UID, the inputs, the mode, the start-up flags and the buffer, the motor speeds, the LEDs, the wheel, the preload
 * engine and output PB0; and the shell command task_test. */
#include "app_l3up.h"

#define CMD_BUFFER_LIMITS 5
#define CMD_PARAM_SET 9
#define CMD_LED 11
#define CMD_INPUTS 8
#define CMD_MODE_GET 12
#define CMD_PRELOAD 13
#define CMD_WHEEL 14
#define CMD_INIT_FLAGS 0x15
#define CMD_OUTPUT_B0 0x30
#define DB_KEY_MODE 6
#define PULL_BACK_OUT 1
#define CMD_UID 0x5b
#define STATUS_REFUSED 1
#define UID_REPLY_BYTES 8

int command_length_wrong(uint8_t cmd, uint8_t len, uint8_t want)
{
    if (len != want) {
        reply_frame_send(cmd, STATUS_REFUSED, NULL, 0);
        return 1;
    }
    return 0;
}

void climate_request(void)
{
    reply_frame_send(0x52, 0xff, NULL, 0);
}

void uid_report(void)
{
    uint32_t uid[3];

    uid[0] = DEVICE_UID[0];
    uid[1] = DEVICE_UID[1];
    uid[2] = DEVICE_UID[2];
    uid[1] &= uid[2];
    reply_frame_send(CMD_UID, 0, (const uint8_t *)uid, UID_REPLY_BYTES);
}

void echo_next(uint8_t v)
{
    uint8_t next = v < 0xff ? (uint8_t)(v + 1) : 0;

    reply_frame_send(0x55, 0, &next, 1);
}

void speed_command(const uint8_t *frame)
{
    uint8_t status = 0;
    struct speeds *speeds = g_speed_params;

    if (frame[4] == 0 && frame[5] == 0)
        speeds->feeder_forward = frame[6];
    else if (frame[4] == 0 && frame[5] == 1)
        speeds->feeder_back = frame[6];
    else if (frame[4] == 1 && frame[5] == 0)
        speeds->hub_forward = frame[6];
    else if (frame[4] == 1 && frame[5] == 1)
        speeds->hub_back = frame[6];
    else {
        reply_frame_send(CMD_PARAM_SET, STATUS_REFUSED, NULL, 0);
        return;
    }
    reply_frame_send(CMD_PARAM_SET, 0, &status, 1);
}

void led_command(uint8_t mode)
{
    led_set(mode, g_slot_sel.fed);
    reply_frame_send(CMD_LED, 0, NULL, 0);
}

void buffer_report(void)
{
    uint8_t limits = (uint8_t)buffer_status();

    reply_frame_send(CMD_BUFFER_LIMITS, 0, &limits, 1);
}

/* A bit per slot whose input reads low, which is filament there: the slots' own sensors, or the hub's. */
void inputs_report(uint8_t which)
{
    uint8_t bits = 0;

    if (which == 0) {
        for (int i = 0; i < CFS_SLOTS; i++)
            bits |= (uint8_t)((1 - input_read((uint8_t)i)) << i);
    } else if (which == 1) {
        for (int i = 0; i < CFS_SLOTS; i++)
            bits |= (uint8_t)((1 - hub_input_read((uint8_t)i)) << i);
    } else {
        reply_frame_send(CMD_INPUTS, STATUS_REFUSED, NULL, 0);
        return;
    }
    reply_frame_send(CMD_INPUTS, 0, &bits, 1);
}

/* A float goes over the bus with its high byte first. */
void float_to_frame(uint8_t *out, float value)
{
    const uint8_t *bytes = (const uint8_t *)&value;

    for (uint32_t i = 0; i < sizeof value; i++)
        out[3 - i] = bytes[i];
}

void wheel_command(uint8_t op)
{
    uint8_t mm[4];

    if (op == 0) {
        wheel_zero();
        reply_frame_send(CMD_WHEEL, 0, NULL, 0);
    } else if (op == 1) {
        float_to_frame(mm, wheel_mm());
        reply_frame_send(CMD_WHEEL, 0, mm, sizeof mm);
    } else {
        reply_frame_send(CMD_WHEEL, STATUS_REFUSED, NULL, 0);
    }
}

/* data: a slot mask and what to do: 0 stop the engine, 1 run it, 2 and 3 a forced preload of the slots. */
void preload_command(const uint8_t *data)
{
    int error = 0;

    switch (data[1]) {
    case 0:
        preload_close();
        break;
    case 1:
        preload_mode_run();
        break;
    case 2:
        error = forced_preload(data[0], 1);
        break;
    case 3:
        error = forced_preload(data[0], 0);
        break;
    default:
        error = STATUS_REFUSED;
        break;
    }
    if (error)
        box_state_request((uint8_t)error);
    reply_frame_send(CMD_PRELOAD, (uint8_t)error, NULL, 0);
}

void mode_report(void)
{
    const uint8_t *stored = database_get_value(DB_KEY_MODE);
    uint8_t mode = *stored;

    if (g_box.test_mode != mode)
        g_box.test_mode = mode;
    reply_frame_send(CMD_MODE_GET, 0, &mode, 1);
}

/* 16 bytes, the first six a driver's number from 1 in the high half and its flag. */
void init_flags_report(void)
{
    uint8_t out[16] = {0};
    const uint8_t *flags = (const uint8_t *)&g_init_flags;

    for (uint8_t i = 0; i < INIT_FLAGS_SENT; i++)
        out[i] = (uint8_t)((i << 4) + 0x10) | flags[i];
    reply_frame_send(CMD_INIT_FLAGS, 0, out, sizeof out);
}

void output_b0_command(uint8_t on)
{
    output_b0_set(on);
    reply_frame_send(CMD_OUTPUT_B0, 0, NULL, 0);
}

static void out_and_back(uint8_t slot)
{
    uint8_t done;

    feed_top_to_hub(slot);
    feed_until_odometer_still();
    slots_pull_back(slot, PULL_BACK_OUT, &done);
}

/* task_test 0 slot 0: filament out to the hub and on; 1 slot 0: back; 2 slot n: both, n times, a slot past 3 for all. */
int task_test(int argc, char **argv)
{
    uint8_t done;

    if (argc != 4) {
        rt_kprintf("task_tset [0(out)/1(back)/2(out+back)] [motor_id] [times]");
        return 0;
    }
    uint8_t task = (uint8_t)atoi(argv[1]);
    uint8_t slot = (uint8_t)atoi(argv[2]);
    uint32_t times = (uint32_t)atoi(argv[3]);
    if (task == 0) {
        feed_top_to_hub(slot);
        feed_until_odometer_still();
        hub_stop();
    } else if (task == 1) {
        slots_pull_back(slot, PULL_BACK_OUT, &done);
    } else if (task == 2) {
        while (times--) {
            if (slot < CFS_SLOTS) {
                out_and_back(slot);
            } else {
                for (uint8_t i = 0; i < CFS_SLOTS; i++)
                    out_and_back(i);
            }
        }
    }
    return 0;
}
