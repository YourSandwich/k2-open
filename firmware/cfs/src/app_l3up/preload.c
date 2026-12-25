/* cfs0 app: the preload thread (cfs_feed.decode.md, "4. Preload engine"): a slot with new filament is pulled taut, then
 * fed past the reader for the tag's text; how far the wheel turns between two passes of the tag gives how full the
 * spool is. The two slots of a reader lie side by side, so the neighbour's tag is moved out of the way first. */
#include "app_l3up.h"

#define SLOT_IN 0
#define SLOT_OUT 1
#define FULL_SPEED 0xff
#define NEIGHBOUR_TRIES 3
#define UID_RETRIES 1
#define CARDS_MANY 2
#define SETTLE_MS 200
#define NUDGE_MS 400
#define NUDGE_REST_MS 200
#define NUDGE_MANY_REST_MS 800
#define NUDGE_BESIDE_REST_MS 100
#define HUB_FED_MS 400
#define HUB_NUDGES 3
#define HUB_NUDGE_SPEED 0xa0
#define HUB_NUDGE_MS 800
#define HUB_NUDGE_REST_MS 200
#define TURN_SPEED 0x78
#define TURN_MS 20000
#define TURN_POLL_MS 5
#define TURN_MAX_MM 1250.0f
#define TAG_CHECK_MS 2
#define TAG_STAY_MS 1000
#define TAG_GONE_POLLS 16
#define SPOOL_MOVED_MM 1.0f
#define UID_BYTES 8
#define READ_ROUNDS 5
#define READ_TRIES 3
#define READ_STOP_MS 10
#define READ_REST_MS 500
#define READ_BACK_MS 1000
#define READ_BACK_REST_MS 10
#define READ_SPEED 100
#define READ_POLLS 3000
#define BESIDE_TRIES 3
#define FINISH_REST_MS 300

/* The wheel's millimetres in one turn of an empty and of a full spool, 48 and 86 mm in radius, and in half an empty
 * one's, which only two tags in a row can give; the areas in mm2 follow from the radii, pi being 3.14. */
#define TWO_PI 6.28f
#define PI 3.14f
#define EMPTY_RADIUS 48.0f
#define FULL_RADIUS 86.0f
#define HALF_TURN_MM (PI * EMPTY_RADIUS)
#define EMPTY_TURN_MM (TWO_PI * EMPTY_RADIUS)
#define TURN_RANGE_MM (TWO_PI * FULL_RADIUS - EMPTY_TURN_MM)
#define EMPTY_AREA (PI * EMPTY_RADIUS * EMPTY_RADIUS)
#define AREA_RANGE (PI * FULL_RADIUS * FULL_RADIUS - EMPTY_AREA)

#define LOG(head, ...)                                                                                                 \
    do {                                                                                                               \
        rt_kprintf(head);                                                                                              \
        rt_kprintf(__VA_ARGS__);                                                                                       \
        rt_kprintf("\033[0m\n");                                                                                       \
    } while (0)
#define LOG_D(...) LOG("\033[0m[D/preloading] ", __VA_ARGS__)
#define LOG_I(...) LOG("\033[32m[I/preloading] ", __VA_ARGS__)
#define LOG_W(...) LOG("\033[33m[W/preloading] ", __VA_ARGS__)
#define LOG_E(...) LOG("\033[31m[E/preloading] ", __VA_ARGS__)

const struct slot_readers g_slot_readers = {
    .reader = {0, 0, 1, 1}, .antenna = {0, 1, 0, 1}, .neighbour = {1, 0, 3, 2}};

struct spot {
    uint8_t slot;
    uint8_t reader;
    uint8_t antenna;
    uint8_t neighbour;
};

/* How a pass of the tag ended; TAG_OTHER starts the slot over. */
enum { TAG_READ, READ_FAILED, TURN_TIME, TAG_BESIDE, SPOOL_STILL, TURN_TOO_FAR, TAG_OTHER };

static int tag_find(const struct spot *at)
{
    return rfid_tag_find(at->reader, at->antenna);
}

/* The next three move the neighbour and return 1 when its output refused. */
static int neighbour_turn(uint8_t slot, int announce)
{
    if (slot_output_set(slot, SLOT_IN, FULL_SPEED))
        return 1;
    pretension_reverse_wait(slot);
    feeders_stop();
    if (announce)
        LOG_D("other_slot_id FEEDER_DIR_OUT");
    if (slot_output_set(slot, SLOT_OUT, FULL_SPEED))
        return 1;
    if (pretension_forward_wait(slot))
        LOG_E("(rfid move)hub pullout fil detect timeout");
    feeders_stop();
    return 0;
}

static int neighbour_nudge(uint8_t slot, int32_t rest_ms)
{
    if (slot_output_set(slot, SLOT_OUT, FULL_SPEED))
        return 1;
    rt_thread_mdelay(NUDGE_MS);
    feeders_stop();
    rt_thread_mdelay(rest_ms);
    return 0;
}

static int neighbour_settle(const struct spot *at, int announce)
{
    if (!slot_has_filament(at->neighbour))
        return 0;
    if (neighbour_turn(at->neighbour, announce))
        return 1;
    rt_thread_mdelay(SETTLE_MS);
    return 0;
}

/* Before the feed the reader should see no tag, the neighbour's least of all; 1 when an output refused. */
static int reader_clear(const struct spot *at, uint8_t tries)
{
    if (!tag_find(at)) {
        LOG_D("== first detect a card");
        LOG_D("other_slot_id FEEDER_DIR_IN");
        if (neighbour_settle(at, 1))
            return 1;
        if (!tag_find(at)) {
            LOG_D("rfid has a card");
            for (uint8_t i = 0; i < tries; i++) {
                LOG_D("move count:%d", i);
                if (neighbour_nudge(at->neighbour, NUDGE_REST_MS))
                    return 1;
                if (tag_find(at)) {
                    LOG_D("first detect success");
                    break;
                }
            }
        }
    }
    if (tag_find(at) == CARDS_MANY) {
        LOG_D("==detect multi cards");
        if (neighbour_settle(at, 0))
            return 1;
        for (uint8_t i = 0; i < tries; i++) {
            LOG_D("move count:%d", i);
            if (tag_find(at) != CARDS_MANY)
                break;
            if (neighbour_nudge(at->neighbour, NUDGE_MANY_REST_MS))
                return 1;
        }
    }
    return 0;
}

/* The filament to the hub, and on while the slot's own tag happens to lie at the reader. */
static void feed_to_start(const struct spot *at)
{
    if (feed_top_to_hub(at->slot))
        LOG_E("margin_estimation_and_read_rfid feed hub timeout");
    rt_thread_mdelay(HUB_FED_MS);
    rfid_reader_start(at->reader);
    if (tag_find(at))
        return;
    for (uint8_t i = 0; i < HUB_NUDGES; i++) {
        LOG_D("hub move count:%d", i);
        if (tag_find(at))
            break;
        hub_forward(HUB_NUDGE_SPEED);
        rt_thread_mdelay(HUB_NUDGE_MS);
        hub_stop();
        rt_thread_mdelay(HUB_NUDGE_REST_MS);
    }
}

static uint32_t ticks_ahead(int32_t ms)
{
    uint32_t now = rt_tick_get();

    return now + rt_tick_from_millisecond(ms);
}

static int past(uint32_t deadline)
{
    return (int32_t)(rt_tick_get() - deadline) >= 0;
}

/* The tag came to the reader for the second time: the same tag ends the turn, another one starts the slot over. */
static int tag_again(const struct spot *at, const uint8_t *uid, uint8_t *uid_retries, float *last)
{
    uint8_t now[UID_BYTES];
    uint8_t len = rfid_uid_get(at->reader, at->antenna, now);

    if (memcmp(uid, now, len) == 0) {
        *last = wheel_mm();
        LOG_D("end_rfid_fil_len:%d\n", (int)*last);
        rt_kprintf("-------------------------------------------\n");
        return TAG_READ;
    }
    if (*uid_retries == 0)
        return TAG_BESIDE;
    if (pull_back_hub(at->slot, 0) == 0)
        pull_back_hub_sensor(at->slot, 0);
    --*uid_retries;
    LOG_W("different rfid uid detected, retry ...");
    return TAG_OTHER;
}

/* The spool turned by the hub until its tag passed the reader twice; first and last are the wheel's millimetres there. */
static int spool_turn(const struct spot *at, uint8_t *uid_retries, float *first, float *last)
{
    uint8_t uid[UID_BYTES];
    uint8_t near = 0;

    feeders_stop_0();
    hub_forward(TURN_SPEED);
    float start = wheel_mm();
    *first = *last = 0.0f;
    uint32_t deadline = ticks_ahead(TURN_MS);
    uint32_t stay = ticks_ahead(TAG_STAY_MS);
    for (;;) {
        if (tag_find(at)) {
            stay = ticks_ahead(TAG_STAY_MS);
            if (near)
                near--;
        } else {
            rt_thread_mdelay(TAG_CHECK_MS);
            if (!tag_find(at)) {
                if (near == 0) {
                    LOG_I("detect rfid:%d\n", g_engine.passes);
                    if (g_engine.passes == 0) {
                        rfid_uid_get(at->reader, at->antenna, uid);
                        *first = *last = wheel_mm();
                        LOG_D("start_rfid_fil_len:%d\n", (int)*first);
                    }
                    if (g_engine.passes == 1)
                        return tag_again(at, uid, uid_retries, last);
                    g_engine.passes++;
                }
                near = TAG_GONE_POLLS;
                if (past(stay)) {
                    float moved = __builtin_fabsf(wheel_mm() - start);
                    if (float_bits(moved) < float_bits(SPOOL_MOVED_MM)) {
                        LOG_W("rfid continuous detect timeout, spool not move(move_length=%d.%02d), plese check motor\n",
                              (int)moved, hundredths(moved));
                        return SPOOL_STILL;
                    }
                    LOG_W("rfid continuous detect timeout, plese move next the slot\n");
                    return TAG_BESIDE;
                }
            }
        }
        rt_thread_mdelay(TURN_POLL_MS);
        if (past(deadline)) {
            LOG_W("margin estimation timeout, plese check the odometer of hub\n");
            return TURN_TIME;
        }
        float moved = wheel_mm() - start;
        if (((uint32_t)float_bits(moved) > (uint32_t)float_bits(-TURN_MAX_MM) ||
             float_bits(moved) > float_bits(TURN_MAX_MM)) &&
            g_engine.passes == 0) {
            LOG_W("feed filament exceed max length, start_pos=%d, curr_pos=%d, result=%d\n", (int)start,
                  (int)wheel_mm(), (int)moved);
            return TURN_TOO_FAR;
        }
    }
}

/* The tag's text into the engine; between two tries the spool goes back a little and up to the tag again. */
static int spool_tag_read(const struct spot *at)
{
    uint8_t rounds = READ_ROUNDS;
    int error;

    do {
        rt_thread_mdelay(READ_STOP_MS);
        hub_stop();
        rt_thread_mdelay(READ_REST_MS);
        error = rfid_tag_read(at->reader, at->antenna, READ_TRIES);
        if (error) {
            slot_on_hub_reverse(at->slot, FULL_SPEED, FULL_SPEED);
            rt_thread_mdelay(READ_BACK_MS);
            feeders_stop();
            rt_thread_mdelay(READ_BACK_REST_MS);
            hub_forward(READ_SPEED);
            for (int polls = 0; polls < READ_POLLS && tag_find(at); polls++)
                rt_thread_mdelay(1);
            hub_stop();
        }
    } while (--rounds && error);
    if (error) {
        LOG_W("the number of RFID retries read message is exhausted");
        return READ_FAILED;
    }
    tag_text_print(at->reader, at->antenna);
    tag_high_print(at->reader, at->antenna);
    engine_tag_text_set(at->slot, &g_tag_text[at->reader][at->antenna]);
    engine_tag_high_set(at->slot, &g_tag_high[at->reader][at->antenna]);
    return TAG_READ;
}

/* After a turn that saw the neighbour's tag; 1 when an output refused. */
static int neighbour_away(const struct spot *at, uint8_t tries)
{
    if (neighbour_settle(at, 0))
        return 1;
    rfid_reader_start(at->reader);
    if (tag_find(at))
        return 0;
    for (uint8_t i = 0; i < BESIDE_TRIES; i++) {
        rfid_reader_start(at->reader);
        if (!tag_find(at) && neighbour_nudge(at->neighbour, NUDGE_BESIDE_REST_MS))
            return 1;
    }
    rfid_reader_start(at->reader);
    if ((!tag_find(at) || tries <= 1) && slot_has_filament(at->neighbour))
        return neighbour_turn(at->neighbour, 0);
    return 0;
}

static uint8_t percent_of(float turn, float share)
{
    uint8_t percent = PERCENT_UNKNOWN;
    if (!(turn < 0.0f)) {
        percent = (uint8_t)(uint32_t)(share * 100.0f + 0.5f);
        if (percent > 100)
            percent = 100;
        else if (percent == 0)
            percent = 1;
    }
    return percent;
}

void margin_estimation_and_read_rfid(uint8_t slot)
{
    const struct spot at = {slot, g_slot_readers.reader[slot], g_slot_readers.antenna[slot],
                            g_slot_readers.neighbour[slot]};
    uint8_t tries = NEIGHBOUR_TRIES, uid_retries = UID_RETRIES;
    int error, known;
    float first, last, turn;

    __aeabi_memclr4(&g_engine.tag[slot], sizeof g_engine.tag[slot]);
    g_engine.high[slot] = (struct tag_high){0};
    g_engine.percent[slot] = PERCENT_UNKNOWN;
    if (g_box.connected)
        slot_led_set(slot, 0);
    for (;;) {
        g_engine.passes = 0;
        rfid_reader_start(at.reader);
        if (reader_clear(&at, tries))
            return;
        feed_to_start(&at);
        error = spool_turn(&at, &uid_retries, &first, &last);
        if (error == TAG_OTHER)
            continue;
        if (error == TAG_READ)
            error = spool_tag_read(&at);
        known = error == TAG_READ;
        hub_stop();
        feeders_stop();
        cmd_parse_back_stage2(g_engine.slot);
        turn = last > first ? last - first : first - last;
        if (error ? error != TAG_BESIDE : float_bits(turn) > float_bits(HALF_TURN_MM))
            break;
        LOG_W("rfid detected next to it, move it");
        if (neighbour_away(&at, tries))
            return;
        if (tries == 0) {
            LOG_W("the number of RFID retries next to the move is exhausted\n");
            known = 0;
            break;
        }
        tries--;
    }
    if (float_bits(turn) < float_bits(EMPTY_TURN_MM)) {
        LOG_W("fil_len_per_rotation=%d !!!", (int)turn);
        known = 0;
        turn = EMPTY_TURN_MM;
    }
    float radius = turn / TWO_PI;
    uint8_t by_turn = percent_of(turn, (turn - EMPTY_TURN_MM) / TURN_RANGE_MM);
    uint8_t by_area = percent_of(turn, (radius * PI * radius - EMPTY_AREA) / AREA_RANGE);
    if (error) {
        g_engine.percent[slot] = PERCENT_UNKNOWN;
        if (secure_chip_get() == 1) {
            __aeabi_memclr4(&g_engine.tag[slot], sizeof g_engine.tag[slot]);
            fila_clear(slot);
        }
    } else {
        g_engine.percent[slot] = by_area;
        if (secure_chip_get() == 1) {
            if (!known)
                by_area = PERCENT_UNKNOWN;
            rfid_mgr_fila_save(slot, by_area);
        }
    }
    LOG_D("rfid_fil_len_per_rotation=%d, circumference_percent=%d%%, area_percent=%d%%\n", (int)turn, by_turn, by_area);
}

void preload_finish(void)
{
    g_engine.state = STATE_IDLE;
    slot_preload_done(g_engine.slot);
    g_box.state = BOX_IDLE;
    rt_thread_mdelay(FINISH_REST_MS);
}

static uint8_t insert_queue_take(void)
{
    uint8_t slot = g_engine.insert_queue[0], i;

    if (slot == SLOT_NONE)
        return slot;
    for (i = 0; i < CFS_SLOTS - 1; i++)
        g_engine.insert_queue[i] = g_engine.insert_queue[i + 1];
    g_engine.insert_queue[i] = SLOT_NONE;
    return slot;
}

void preload_step(void)
{
    uint8_t slot;

    switch (g_engine.state) {
    case STATE_START:
        if (g_control.mode == 1 && g_box.state != BOX_IDLE)
            return;
        g_engine.state = STATE_PRETENSION;
        g_engine.slot = g_control.forced_slot;
        g_slots_present |= (uint8_t)(1u << g_engine.slot);
        return;
    case STATE_IDLE:
        if (!box_idle_untightened()) {
            insert_queue_clear();
            return;
        }
        slot = insert_queue_take();
        if (slot == SLOT_NONE || hub_any_pin_held_low())
            return;
        LOG_I("slot%d start preloading", slot);
        g_engine.state = STATE_PRETENSION;
        g_engine.slot = slot;
        return;
    case STATE_CHECK_HUB:
        LOG_I("STATE_CHECK_HUB");
        if (hub_any_pin_held_low()) {
            LOG_W("hub has filament");
            break;
        }
        g_engine.state = STATE_READ_RFID;
        return;
    case STATE_PRETENSION:
        if (g_control.mode != 0)
            g_box.state = BOX_PRELOAD;
        LOG_I("slot%d pretension", g_engine.slot);
        pretension_run(g_engine.slot);
        if (g_control.mode == 0)
            break;
        g_engine.state = STATE_CHECK_HUB;
        return;
    case STATE_READ_RFID:
        if (!g_control.forced[g_engine.slot] && !slot_pin_low_50ms(g_engine.slot))
            break;
        LOG_I("slot%d read rfid and margin estimation", g_engine.slot);
        g_box.state = BOX_PRELOAD;
        reverse_detooth_arm();
        margin_estimation_and_read_rfid(g_engine.slot);
        reverse_detooth_disarm();
        feeders_stop_0();
        if (g_box.connected)
            led_idle_show();
        break;
    default:
        return;
    }
    preload_finish();
}

void preload_thread(void *parameter)
{
    (void)parameter;
    engine_init();
    if (secure_chip_get() == 1)
        fm15_init();
    for (;;) {
        preload_step();
        rt_thread_mdelay(1);
        if (secure_chip_get() == 1)
            rfid_mgr_fila_task();
    }
}
