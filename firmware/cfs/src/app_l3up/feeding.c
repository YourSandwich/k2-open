/* cfs0 app: a load, by the stages the host asks for (commands 0x10, 0x12 and 0x13): from the slot to the hub and past
 * it, on to the toolhead while the wheel turns, until the buffer is full, then into the extruder
 * (cfs_feed.decode.md, "0x10 EXTRUDE_PROCESS"). */
#include "app_l3up.h"

#define CMD_EXTRUDE_PROCESS 0x10
#define CMD_FEED 0x12
#define CMD_EXTRUDE_PROCESS_MODEL2 0x13
#define STATUS_BAD_CRC 2
#define INPUT_POLL_MS 10
#define TO_HUB_POLLS 700
#define TO_HUB_RETRY_POLLS 300
#define INPUT_IN_A_ROW 10
#define TRIES 3
#define TO_HUB_BACK_MS 50
#define PAST_HUB_BITS 0xc1a00000u /* -20.0f */
#define PAST_HUB_POLLS 100
#define PAST_HUB_RETRY_POLLS 200
#define PAST_HUB_BACK_MS 200
#define WHEEL_POLL_MS 20
#define SLOT_CHECKS 30
#define SLOT_IN_A_ROW 5
#define FEED_POLLS 1250u
#define FEED_STILL_POLLS 25u
#define FEED_STILL_MM 0.01f
#define FEED_MAX_MM 3000.0f
#define BUFFER_FULL_INDEX 1
#define BUFFER_FULL_MS 3000
#define PRESS_POLLS 15
#define FRAME_HEAD 0xf7
#define STAGE_FRAME_BYTES 9
#define STAGE_FRAME_REST_MS 2
#define FLUSH_ROUNDS 3
#define STAGE_POSITION 5
#define STAGE_BUFFER 6

#define LOG_D(...)                                                                                                     \
    do {                                                                                                               \
        rt_kprintf("\033[0m[D/system] ");                                                                              \
        rt_kprintf(__VA_ARGS__);                                                                                       \
        rt_kprintf("\033[0m\n");                                                                                       \
    } while (0)
#define LOG_FEED(...)                                                                                                  \
    do {                                                                                                               \
        rt_kprintf("\033[32m[I/feed] ");                                                                               \
        rt_kprintf(__VA_ARGS__);                                                                                       \
        rt_kprintf("\033[0m\n");                                                                                       \
    } while (0)

void odometer_print(const char *format, const char *who, float mm)
{
    rt_kprintf(format, who, (int)mm, hundredths_abs(mm));
}

/* Stops the hub, and either every feeder or the slot's own. */
void motors_stop(uint8_t slot, int all)
{
    hub_stop();
    if (all == 1)
        feeders_stop();
    else if (all == 0)
        slot_output_restore(slot);
}

/* 0 once the slot's hub input read level so many times in a row, else 1; a poll every 10 ms. */
int hub_input_wait(uint8_t slot, uint32_t polls, int level, uint8_t in_a_row)
{
    uint8_t left = in_a_row;

    while (polls--) {
        if (hub_input_read(slot) == level)
            left--;
        else
            left = in_a_row;
        if (left == 0)
            return 0;
        rt_thread_mdelay(INPUT_POLL_MS);
    }
    return 1;
}

int feed_to_hub(uint8_t slot, int retry)
{
    slot_off_hub_forward(slot, g_feed_speeds->feeder_forward, g_feed_speeds->hub_fetch);
    if (retry == 1) {
        for (uint8_t i = 0; i < TRIES; i++) {
            if (hub_input_wait(slot, TO_HUB_RETRY_POLLS, 0, INPUT_IN_A_ROW) == 0)
                return 0;
            slot_output_set(slot, 1, g_feed_speeds->feeder_back);
            rt_thread_mdelay(TO_HUB_BACK_MS);
            slot_output_set(slot, 0, g_feed_speeds->feeder_forward);
        }
    } else if (hub_input_wait(slot, TO_HUB_POLLS, 0, INPUT_IN_A_ROW) == 0) {
        return 0;
    }
    motors_stop(slot, 1);
    return ERR_NOT_AT_HUB;
}

/* Feeding turns the wheel down: past the hub is 20 mm below start, which stock tests on the bits, unsigned. */
static int moved_past_hub(float start, uint8_t polls, float *moved)
{
    for (uint8_t i = 0; i < polls; i++) {
        *moved = wheel_mm() - start;
        if ((uint32_t)float_bits(*moved) >= PAST_HUB_BITS)
            return 1;
        rt_thread_mdelay(WHEEL_POLL_MS);
    }
    return 0;
}

int feed_hub_outside(uint8_t slot, int retry)
{
    float moved;
    float start = wheel_mm();
    int past = 0;

    odometer_print("%s: last_odom = %d.%02dmm\n", __func__, start);
    if (retry == 1) {
        for (uint8_t i = 0; i < TRIES; i++) {
            past = moved_past_hub(start, PAST_HUB_RETRY_POLLS, &moved);
            if (past)
                break;
            slot_on_hub_reverse(slot, g_feed_speeds->hub_back, g_feed_speeds->feeder_back);
            rt_thread_mdelay(PAST_HUB_BACK_MS);
            slot_off_hub_forward(slot, g_feed_speeds->feeder_forward, g_feed_speeds->hub_forward);
            start = wheel_mm();
        }
    } else {
        past = moved_past_hub(start, PAST_HUB_POLLS, &moved);
    }
    if (past) {
        motors_stop(slot, 0);
        return 0;
    }
    motors_stop(slot, 1);
    odometer_print("%s: odom - last_odom = %d.%02dmm\n", __func__, moved);
    return ERR_NOT_PAST_HUB;
}

int feed_top_to_hub(uint8_t slot)
{
    rt_kprintf("%s: %d!\n", __func__, slot);
    if (g_box.connected)
        slot_led_set(slot, 0);
    int error = feed_to_hub(slot, 0);
    if (error == 0)
        error = feed_hub_outside(slot, 0);
    rt_kprintf("%s: %d end\n", __func__, slot);
    return error;
}

/* Takes an idle box into RELOAD for a slot that holds filament, and pulls the other slots' filament out of the hub. */
int feed_prepare(uint8_t slot)
{
    if (g_box.state != BOX_IDLE) {
        LOG_D("err_status= %d ", g_box.state);
        return ERR_STATE;
    }
    if (engine_in_pretension()) {
        LOG_D("pretension now, not allow feeding!");
        return ERR_STATE;
    }
    g_box.state = BOX_RELOAD;
    trigger_detectors_reset_a();
    for (uint8_t i = 0; i < SLOT_CHECKS; i++) {
        rt_thread_mdelay(1);
        if (slot_low_trigger(slot, 0, SLOT_IN_A_ROW))
            return other_slots_pull_back(slot);
    }
    return ERR_NO_FILAMENT;
}

int cmd_parse_out_stage1(uint8_t slot)
{
    int error = feed_prepare(slot);

    if (error == 0)
        error = feed_top_to_hub(slot);
    if (error == 0) {
        g_detooth.armed = 1;
        detooth_hub_run();
        g_detooth.armed = 0;
    }
    LOG_D("%s end\n", __func__);
    return error;
}

int cmd_parse_out_stage1_mode3(uint8_t slot)
{
    int error = feed_prepare(slot);

    if (error == 0)
        error = feed_top_to_hub(slot);
    LOG_D("%s end\n", __func__);
    return error;
}

/* The stage a frame for this box asks for, 5 or 6; 0 for any other frame, 0xff for a wrong checksum. */
uint8_t feed_stage_of_frame(const uint8_t *frame)
{
    if (frame[1] != *g_stage_addr || frame[4] != CMD_EXTRUDE_PROCESS)
        return 0;
    if (crc8(&frame[2], 6) != frame[8])
        return 0xff;
    return frame[6] == STAGE_POSITION || frame[6] == STAGE_BUFFER ? frame[6] : 0;
}

/* While a stage runs, the bus thread stands in it: this reads the uart in its place and drops what is no stage. */
uint8_t feed_stage_poll(void)
{
    uint8_t in[128];

    if ((uint8_t)rt_device_read(g_rs485_device, 0, in, 1) == 0)
        return 0;
    if (in[0] == FRAME_HEAD) {
        rt_thread_mdelay(STAGE_FRAME_REST_MS);
        uint8_t got = (uint8_t)(rt_device_read(g_rs485_device, 0, &in[1], STAGE_FRAME_BYTES - 1) + 1);
        if (got != STAGE_FRAME_BYTES)
            return 0;
        uint8_t stage = feed_stage_of_frame(in);
        if (stage == STAGE_POSITION || stage == STAGE_BUFFER)
            return stage;
    }
    for (uint8_t i = 0; i < FLUSH_ROUNDS; i++)
        if ((uint8_t)rt_device_read(g_rs485_device, 0, in, sizeof in) < sizeof in)
            break;
    return 0;
}

static int buffer_fill(void)
{
    LOG_FEED("stage 7: enter buffer_check\n");
    int timed_out = buffer_wait(BUFFER_FULL_INDEX, BUFFER_FULL_MS);
    hub_stop();
    uint8_t error = 0;
    if (timed_out) {
        rt_kprintf("\033[33m[W/feed] ");
        rt_kprintf("feeding timeout, buffer not full\n");
        rt_kprintf("\033[0m\n");
        error = ERR_BUFFER_NOT_FULL;
    } else {
        LOG_FEED("feeding stop, buffer full\n");
    }
    box_state_set(error);
    reply_frame_send(CMD_EXTRUDE_PROCESS, error, NULL, 0);
    return 0;
}

/* Stage 5: feeds on to the toolhead and answers the host's questions for the position until it asks for the buffer. */
int feed_until_stage7(void)
{
    uint8_t mm[4];
    uint32_t still = 0;

    hub_forward(g_stage_speeds->hub_feed);
    float start = wheel_mm(), prev = start;
    for (uint32_t i = 0; i < FEED_POLLS; i++) {
        rt_thread_mdelay(WHEEL_POLL_MS);
        float now = wheel_mm();
        uint8_t stage = feed_stage_poll();
        if (stage == STAGE_BUFFER)
            return buffer_fill();
        if (stage == STAGE_POSITION) {
            float_to_frame(mm, now);
            reply_frame_send(CMD_EXTRUDE_PROCESS, 0, mm, sizeof mm);
        } else if (stage == 0xff) {
            reply_frame_send(CMD_EXTRUDE_PROCESS, STATUS_BAD_CRC, NULL, 0);
        }
        if (float_bits(start - now) > float_bits(FEED_MAX_MM)) {
            hub_stop();
            return ERR_FEED_TOO_FAR;
        }
        if (float_bits(prev - now) >= float_bits(FEED_STILL_MM)) {
            still = 0;
        } else if (++still >= FEED_STILL_POLLS) {
            LOG_FEED("feeding 500ms timeout, odometer not change\n");
            hub_stop();
            return ERR_FEED_STILL;
        }
        prev = now;
    }
    LOG_FEED("feeding 25s timeout\n");
    hub_stop();
    return ERR_FEED_TIME;
}

int feed_stage8(uint32_t mm)
{
    float start = wheel_mm(), moved;

    hub_forward(g_stage_speeds->hub_press);
    for (uint8_t i = 0; i < PRESS_POLLS; i++) {
        rt_thread_mdelay(WHEEL_POLL_MS);
        float now = wheel_mm();
        rt_kprintf("stage8: %d.%02dmm\n", (int)now, hundredths_abs(now));
        moved = start - now;
        if (moved > (float)mm) {
            hub_stop();
            return 0;
        }
    }
    if ((double)moved < (double)mm - 0.5) {
        LOG_FEED("feeding stop, feed extruder timeout!\n");
        hub_stop();
        return ERR_EXTRUDER;
    }
    hub_stop();
    return 0;
}

static void stage_end(uint8_t command, int error, uint8_t state)
{
    box_state_set(state);
    reply_frame_send(command, (uint8_t)error, NULL, 0);
}

static void position_report(void)
{
    uint8_t bytes[4];
    float mm = wheel_mm();

    float_to_frame(bytes, mm);
    reply_frame_send(CMD_EXTRUDE_PROCESS, g_stage_error, bytes, sizeof bytes);
    if (g_stage_error)
        g_stage_error = 0;
    LOG_D("stage6: %d.%02dmm\n", (int)mm, hundredths_abs(mm));
}

/* Command 0x10; stage counts from 0, the logs and the host's words from 1. */
void cmd_feed_process_2(uint8_t slot, uint8_t stage, uint8_t mm)
{
    int error;

    LOG_D("cmd_feed_process_2 mode: %d\n", stage + 1);
    switch (stage) {
    case 0:
        error = cmd_parse_out_stage1(slot);
        box_state_set((uint8_t)error);
        reply_frame_send(CMD_EXTRUDE_PROCESS, (uint8_t)error, &g_box.state, 1);
        break;
    case 1:
        g_box.state = BOX_RELOAD;
        error = feed_until_odometer_still();
        stage_end(CMD_EXTRUDE_PROCESS, error, (uint8_t)error);
        break;
    case 2:
        g_box.state = BOX_RELOAD;
        error = feed_start_judge(0);
        stage_end(CMD_EXTRUDE_PROCESS, error, (uint8_t)error);
        break;
    case 3:
        stage_end(CMD_EXTRUDE_PROCESS, 0, 0);
        break;
    case 4:
        g_box.state = BOX_RELOAD;
        reply_frame_send(CMD_EXTRUDE_PROCESS, 0, NULL, 0);
        slot_led_set(g_slot_sel.fed, 0);
        g_stage_error = (uint8_t)feed_until_stage7();
        box_state_set(g_stage_error);
        break;
    case 5:
        position_report();
        break;
    case 6:
        g_box.state = BOX_RELOAD;
        slot_led_set(g_slot_sel.fed, 0);
        error = feed_until_buffer_full();
        stage_end(CMD_EXTRUDE_PROCESS, error, (uint8_t)error);
        break;
    case 7:
        g_box.state = BOX_RELOAD;
        slot_led_set(g_slot_sel.fed, 0);
        error = feed_stage8(mm);
        stage_end(CMD_EXTRUDE_PROCESS, error, 0);
        break;
    default:
        rt_kprintf("illegal data\n");
        break;
    }
    LOG_D("cmd_feed_process_2 mode: %d end\n", stage + 1);
}

/* Command 0x12: a load without the detooth run, or a feed by a distance. */
void cmd_feed_process_3(uint8_t slot, uint8_t stage, uint8_t speed, uint16_t mm)
{
    int error;

    LOG_D("%s mode: %d, speed:%d, feed:%dmm\n", __func__, stage + 1, speed, mm);
    if (stage == 0) {
        error = cmd_parse_out_stage1_mode3(slot);
        box_state_set((uint8_t)error);
        reply_frame_send(CMD_FEED, (uint8_t)error, &g_box.state, 1);
    } else if (stage == 1) {
        g_box.state = BOX_RELOAD;
        error = feed_distance(speed, mm);
        stage_end(CMD_FEED, error, (uint8_t)error);
    } else {
        rt_kprintf("illegal data\n");
    }
    LOG_D("%s mode: %d end\n", __func__, stage + 1);
}

void extrude_model2_command(uint8_t slot)
{
    int error = feed_prepare(slot);

    if (error == 0)
        error = feed_top_to_hub(slot);
    if (error == 0)
        error = feed_until_odometer_still();
    stage_end(CMD_EXTRUDE_PROCESS_MODEL2, error, (uint8_t)error);
}
