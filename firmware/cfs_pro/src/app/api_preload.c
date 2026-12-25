/* CFS Pro main board: the thread "preload". A strand that is put in is drawn to the hub, its tag is read and the
 * spool's rest is measured with the tag, 0x0800a468-0x0800b23f of cfs6_236. GPLv3. */
#include <stdlib.h>
#include "app.h"
#include "box.h"
#include "tag.h"

#define SPOOL_TURN 628
#define EMPTY_SPOOL (3.14f * 48 * 48)
#define FULL_SPOOL (3.14f * 86 * 86)
#define DETECT_TIMES 3

enum { TAG_FOUND, TAG_NONE, TAG_COLLISION };
enum { TAG_MOVED = 38 };

/* The kinds of the movements that this thread waits for. */
enum { WAITS_NONE, WAITS_FEED, WAITS_BACK = 3, WAITS_STEP, WAITS_RUN = 6, WAITS_TURN_BACK, WAITS_WIND };

/* What command 0x0D asked for. */
enum { ASKED_NONE, ASKED_RUNS, ASKED_DONE };

static uint8_t detect_count;
static struct rt_timer detect_timer;
static volatile uint8_t detect_mask;
static uint8_t preload_result;
static uint8_t preload_state;
static uint8_t preload_queue[SLOTS];
static uint8_t preload_off;
static rt_tick_t preload_queued_at[SLOTS];
static uint8_t preload_mq_pool[256];
static uint8_t preload_retries;
static struct rt_messagequeue preload_mq;
uint8_t preload_waits = 0;
static struct rt_thread preload_thread;
static uint8_t preload_stack[3072];
static rt_tick_t preload_started;
static uint8_t detect_seen;

static inline __attribute__((always_inline)) void mq_empty(struct motor_message *message)
{
    while (rt_mq_recv(&preload_mq, message, sizeof(*message), 0) == RT_EOK)
        ;
}

static inline __attribute__((always_inline)) void queue_empty(void)
{
    for (uint8_t i = 0; i < SLOTS; i++)
        preload_queue[i] = NO_SLOT;
}

static void queue_add(uint8_t ch)
{
    rt_enter_critical();
    for (uint8_t i = 0; i < SLOTS; i++) {
        if (preload_queue[i] == ch) {
            rt_exit_critical();
            return;
        }
    }
    for (uint8_t i = 0; i < SLOTS; i++) {
        if (preload_queue[i] == NO_SLOT) {
            preload_queue[i] = ch;
            preload_queued_at[ch] = rt_tick_get();
            break;
        }
    }
    rt_exit_critical();
}

static void queue_remove(uint8_t ch)
{
    rt_enter_critical();
    for (uint8_t i = 0; i < SLOTS; i++) {
        if (preload_queue[i] == ch) {
            preload_queue[i] = NO_SLOT;
            for (uint8_t j = i + 1; j < SLOTS; j++) {
                preload_queue[j - 1] = preload_queue[j];
                if (preload_queue[j] == NO_SLOT)
                    break;
            }
            preload_queue[SLOTS - 1] = NO_SLOT;
        }
    }
    rt_exit_critical();
}

static uint8_t queue_pop(void)
{
    uint8_t ch;

    rt_enter_critical();
    ch = preload_queue[0];
    for (uint8_t i = 1; i < SLOTS; i++) {
        preload_queue[i - 1] = preload_queue[i];
        if (preload_queue[i] == NO_SLOT)
            break;
    }
    preload_queue[SLOTS - 1] = NO_SLOT;
    rt_exit_critical();
    return ch;
}

static void filament_detect(void *arg)
{
    uint8_t seen = feed_det_read();
    uint8_t changed, slot, mode;

    if (detect_seen != seen) {
        detect_seen = seen;
        detect_count = 0;
        return;
    }
    if (detect_mask == seen)
        return;
    detect_count++;
    if (detect_count < DETECT_TIMES)
        return;
    detect_count = 0;
    changed = detect_mask ^ seen;
    detect_mask = seen;
    box_loaded_set(detect_mask);
    for (uint8_t i = 0, bit = 1; i < SLOTS; i++, bit <<= 1) {
        if (!(changed & bit))
            continue;
        if (detect_mask & bit) {
            box_fault_set(bit, 1);
            queue_add(i);
            test_detect_count(i);
            if (dry_is_running(i / 2))
                api_dry_send(i / 2, DRY_OFF, 0, 0, 0);
        } else {
            box_fault_set(bit, 2);
            queue_remove(i);
            slot = box_preload_slot_get();
            mode = box_mode_get();
            if (mode == BOX_PRELOAD) {
                if (slot == i && preload_waits)
                    box_abort_set(1);
            } else if (mode == BOX_FEED) {
                if (box_feed_slot_get() == i)
                    box_error_set(i, 80);
            }
        }
    }
}

uint8_t preload_move(uint8_t ch, uint8_t action, uint8_t tries)
{
    struct motor_message message;
    uint8_t result = MOTOR_TIMEOUT;

    do {
        mq_empty(&message);
        api_motor_send(&preload_mq, WAITS_STEP, ch, action);
        if (rt_mq_recv(&preload_mq, &message, sizeof(message), 20000) == RT_EOK) {
            result = message.result;
            if (message.kind == WAITS_STEP && result == 0)
                break;
        }
        tries--;
        rt_thread_mdelay(1);
    } while (tries);
    return result;
}

/* Turns the neighbour's spool back until its tag is out of the reader's sight, or no tag is seen at all. */
uint8_t preload_side_back_rfid(uint8_t side, uint8_t ch, uint8_t tries, uint8_t until_none, uint8_t *found)
{
    struct motor_message message;
    rt_tick_t start;
    uint8_t state, done = 0;

    box_abort_set(0);
    mq_empty(&message);
    if (api_motor_send_wind(&preload_mq, WAITS_WIND, side, 255, 1000) != 0) {
        LOG_W("PRE", "%s send fail ch[%d]", __func__, side);
        *found = TAG_COLLISION;
        return 1;
    }
    start = rt_tick_get();
    state = TAG_COLLISION;
    while (!tick_elapsed(rt_tick_get(), start, rt_tick_from_millisecond(1550))) {
        state = tag_find(ch, tries);
        if (until_none) {
            if (state == TAG_NONE)
                box_abort_set(1);
        } else {
            if (state != TAG_COLLISION)
                box_abort_set(1);
        }
        if (rt_mq_recv(&preload_mq, &message, sizeof(message), 10) == RT_EOK && message.kind == WAITS_WIND) {
            done = 1;
            break;
        }
    }
    box_abort_set(0);
    if (!done) {
        LOG_W("PRE", "%s wait timeout ch[%d]", __func__, side);
        box_abort_set(1);
        api_motor_send(NULL, 0, 0, MOTOR_ABORT);
        rt_thread_mdelay(50);
        mq_empty(&message);
        box_abort_set(0);
        *found = state;
        return 1;
    }
    *found = state;
    return 0;
}

static const uint8_t preload_neighbour[SLOTS] = {1, 0, 3, 2};

static uint8_t preload_run(uint8_t ch, uint16_t ms, uint8_t tries, uint32_t limit)
{
    struct motor_message message;
    uint8_t result = MOTOR_TIMEOUT, again = 1;

    do {
        mq_empty(&message);
        api_motor_send_run(&preload_mq, WAITS_RUN, ch, 1, 120, ms);
        if (rt_mq_recv(&preload_mq, &message, sizeof(message), limit) == RT_EOK) {
            result = message.result;
            if (message.kind == WAITS_RUN && result == 0)
                again = 0;
        }
        if (again) {
            tries--;
            rt_thread_mdelay(1);
        }
    } while (again && tries);
    return result;
}

/* Turns the spools until the reader sees no tag: only then a turn of this spool can be measured. */
static uint8_t preload_tag_away(uint8_t ch, uint8_t side)
{
    uint8_t found, result = MOTOR_TIMEOUT, repeats = 0;

    found = tag_find(ch, 3);
    if (found == TAG_COLLISION) {
again:
        repeats++;
        if (repeats > 5) {
            preload_move(ch, MOTOR_BACK_HUB, 1);
            return result;
        }
        result = preload_move(side, MOTOR_FEED_DET, 1);
        if (result == 0) {
            found = tag_find(ch, 3);
            if (found == TAG_COLLISION) {
                preload_side_back_rfid(side, ch, 1, 0, &found);
                if (found == TAG_COLLISION) {
                    preload_move(side, MOTOR_BACK_HUB, 1);
                    preload_move(ch, MOTOR_BACK_HUB, 1);
                    return TAG_MOVED;
                }
            }
        } else {
            preload_move(side, MOTOR_BACK_HUB, 1);
            return result;
        }
    }
    preload_move(ch, MOTOR_BACK_HUB, 1);
    if (preload_move(ch, MOTOR_FEED_HUB, 3) == 0) {
        found = tag_find(ch, 1);
        if (found == TAG_NONE)
            return 0;
        if (preload_run(ch, 150, 3, 3000) == 0) {
            found = tag_find(ch, 1);
            if (found == TAG_NONE)
                return 0;
            if (found == TAG_COLLISION)
                goto again;
            found = tag_find(ch, 2);
            if (found == TAG_NONE)
                return 0;
            if (preload_move(side, MOTOR_FEED_DET, 1) == 0) {
                found = tag_find(ch, 3);
                if (found == TAG_NONE)
                    return 0;
                preload_side_back_rfid(side, ch, 2, 1, &found);
                if (found == TAG_NONE)
                    return 0;
            } else {
                preload_move(side, MOTOR_BACK_HUB, 1);
            }
        }
    }
    preload_move(ch, MOTOR_BACK_HUB, 1);
    return result;
}

/* Turns the spool back a little and slowly on again, to read a tag that has left the reader's sight. */
static uint8_t preload_read_again(uint8_t ch, struct motor_message *message)
{
    rt_tick_t start;

    mq_empty(message);
    api_motor_send_run(&preload_mq, WAITS_TURN_BACK, ch, 0, 120, 95);
    start = rt_tick_get();
    while (!tick_elapsed(rt_tick_get(), start, rt_tick_from_millisecond(3200))) {
        if (rt_mq_recv(&preload_mq, message, sizeof(*message), 10) == RT_EOK && message->kind == WAITS_TURN_BACK)
            break;
        rt_thread_mdelay(1);
    }
    mq_empty(message);
    api_motor_send_run(&preload_mq, WAITS_RUN, ch, 1, 60, 95);
    start = rt_tick_get();
    while (!tick_elapsed(rt_tick_get(), start, rt_tick_from_millisecond(5000))) {
        if (tag_find(ch, 3) == TAG_FOUND) {
            box_abort_set(1);
            return tag_read(ch, 3);
        }
        rt_thread_mdelay(2);
    }
    return 1;
}

/* What is left on a spool of this girth, 255 when it cannot be true. */
static uint8_t spool_percent(float girth)
{
    float radius = girth / 6.28f;
    float area = 3.14f * radius * radius;
    uint8_t percent;

    if (area < EMPTY_SPOOL * 0.7)
        return 255;
    if (area < EMPTY_SPOOL)
        return 1;
    percent = (area - EMPTY_SPOOL) / (FULL_SPOOL - EMPTY_SPOOL) * 100 + 0.5f;
    if (percent > 100)
        return 100;
    if (percent < 1)
        return 1;
    return percent;
}

/* Feeds until the tag has come round once; the length of that turn is the spool's girth. */
uint8_t preload_rfid(uint8_t ch)
{
    struct motor_message message;
    uint8_t first_uid[8], second_uid[8];
    uint8_t side, state, first_length, second_length, count, seen = 0, done = 0, result = 0;
    float first, second;
    rt_tick_t start;

    if (ch >= SLOTS)
        return 0;
    side = preload_neighbour[ch];
    state = preload_tag_away(ch, side);
    if (state != 0)
        return state;
    api_motor_send_run(&preload_mq, WAITS_RUN, ch, 1, 120, SPOOL_TURN);
    start = rt_tick_get();
    while (!tick_elapsed(rt_tick_get(), start, rt_tick_from_millisecond(10000))) {
        if (tag_find(ch, 3) == TAG_FOUND) {
            first = motor_odom_get(ch);
            first_length = tag_uid(ch, first_uid);
            rt_thread_mdelay(200);
            count = 10;
            while (--count) {
                if (tag_find(ch, 3) != TAG_FOUND) {
                    rt_thread_mdelay(100);
                    break;
                }
                rt_thread_mdelay(150);
            }
            seen = 1;
            break;
        }
        if (rt_mq_recv(&preload_mq, &message, sizeof(message), 10) == RT_EOK && message.kind == WAITS_RUN &&
            message.result == 0)
            break;
        rt_thread_mdelay(1);
    }
    if (seen) {
        box_abort_set(1);
        rt_thread_mdelay(20);
        mq_empty(&message);
        api_motor_send_run(&preload_mq, WAITS_RUN, ch, 1, 120, SPOOL_TURN);
        start = rt_tick_get();
        while (!tick_elapsed(rt_tick_get(), start, rt_tick_from_millisecond(10000))) {
            if (tag_find(ch, 2) == TAG_FOUND) {
                second = motor_odom_get(ch);
                second_length = tag_uid(ch, second_uid);
                box_abort_set(1);
                if (first_length != second_length || memcmp(first_uid, second_uid, first_length) != 0)
                    break;
                if (tag_read(ch, 3) == 0)
                    done = 1;
                else if (preload_read_again(ch, &message) == 0)
                    done = 1;
                break;
            }
            if (rt_mq_recv(&preload_mq, &message, sizeof(message), 10) == RT_EOK && message.kind == WAITS_RUN &&
                message.result == 0)
                break;
            rt_thread_mdelay(1);
        }
        if (done) {
            tag_save(ch, spool_percent(second - first));
            test_rfid_measured = 1;
        }
        result = TAG_MOVED;
    }
    box_abort_set(1);
    rt_thread_mdelay(30);
    mq_empty(&message);
    box_abort_set(0);
    state = preload_move(ch, MOTOR_BACK_HUB, 2);
    if (state != 0)
        return state;
    if (done == 1)
        return 0;
    return result;
}

int preload(int argc, char **argv)
{
    uint8_t mask, ch;

    if (argc >= 2) {
        if (strcmp(argv[1], "init") == 0) {
            queue_empty();
            log_printf(0, "filament detect init\n");
        } else if (strcmp(argv[1], "get") == 0) {
            mask = feed_det_get();
            for (int i = 0; i < SLOTS; i++)
                log_printf(0, "CH%d %s \n", i + 1, mask >> i & 1 ? "has" : "not");
            log_printf(0, "\n");
        } else if (strcmp(argv[1], "margin") == 0) {
            ch = atoi(argv[2]);
            if (ch < SLOTS)
                log_printf(0, "CH%d ret=%d\n", ch + 1, preload_rfid(ch));
        }
        return 0;
    }
    log_printf(0, "Usage: \n");
    log_printf(0, "preload <init>  --init\n");
    log_printf(0, "preload <get>   --get\n");
    log_printf(0, "preload <margin> <ch>   --get\n");
    return 0;
}
CONSOLE_COMMAND(preload, "preload [init/get]");

static void preload_thread_entry(void *arg);

void api_preload_thread_init(void)
{
    rt_mq_init(&preload_mq, "preload_mq", preload_mq_pool, 16, sizeof(preload_mq_pool), RT_IPC_FLAG_FIFO);
    rt_timer_init(&detect_timer, "flilament_detect", filament_detect, NULL, rt_tick_from_millisecond(20),
                  RT_TIMER_FLAG_PERIODIC | RT_TIMER_FLAG_SOFT_TIMER);
    rt_thread_init(&preload_thread, "preload", preload_thread_entry, NULL, preload_stack, sizeof(preload_stack), 5, 10);
    rt_thread_startup(&preload_thread);
}

void preload_finish(void)
{
    struct motor_message message;

    box_abort_set(1);
    api_motor_send(NULL, 0, 0, MOTOR_ABORT);
    mq_empty(&message);
    preload_waits = WAITS_NONE;
    box_preload_slot_set(NO_SLOT);
    box_mode_set(BOX_IDLE);
    if (preload_state == ASKED_RUNS) {
        if ((box_preload_wanted_get() & 0x0F) == 0)
            preload_state = ASKED_DONE;
    }
    box_abort_set(0);
}

void preload_task(void)
{
    struct motor_message message;
    uint8_t ch, result;

    if (box_mode_get() == BOX_IDLE) {
        uint8_t wanted = box_preload_wanted_get() & 0x0F;
        rt_tick_t at;
        uint8_t bit;

        if (wanted == 0) {
            if (preload_state == ASKED_RUNS) {
                LOG_W("PRE", "%s force preload finish", __func__);
                preload_state = ASKED_DONE;
            }
            if (box_power_get() != 0)
                return;
            at = rt_tick_get();
            rt_enter_critical();
            ch = preload_queue[0];
            if (ch < SLOTS)
                at = preload_queued_at[ch];
            rt_exit_critical();
            if (ch >= SLOTS)
                return;
            if (!tick_elapsed(rt_tick_get(), at, rt_tick_from_millisecond(1000)))
                return;
            if (hub_det_read() != 0)
                return;
            ch = queue_pop();
            if (ch >= SLOTS)
                return;
            bit = 1 << ch;
            preload_off = !(box_preload_enabled() & bit);
            box_mode_set(BOX_PRELOAD);
            box_preload_slot_set(ch);
            preload_retries = 1;
            preload_started = rt_tick_get();
            motor_odom_get(ch);
            mq_empty(&message);
            preload_waits = WAITS_FEED;
            api_motor_send(&preload_mq, WAITS_FEED, ch, MOTOR_PRETENSION);
            return;
        }
        ch = box_slot(wanted);
        if (detect_mask >> ch & 1) {
            box_mode_set(BOX_PRELOAD);
            box_preload_slot_set(ch);
            preload_waits = WAITS_BACK;
            mq_empty(&message);
            api_motor_send(&preload_mq, preload_waits, ch, MOTOR_BACK_HUB_ALL);
            preload_started = rt_tick_get();
            preload_state = ASKED_RUNS;
            preload_result = 20;
            preload_off = 0;
        }
        box_preload_wanted_set(wanted & ~(1 << ch));

        return;
    }
    if (box_mode_get() == BOX_PRELOAD) {
        if (preload_waits == WAITS_BACK) {
            if (rt_mq_recv(&preload_mq, &message, sizeof(message), 0) == RT_EOK) {
                if (message.kind != WAITS_BACK)
                    return;
                ch = box_preload_slot_get();
                if (message.result == 0) {
                    mq_empty(&message);
                    preload_waits = WAITS_FEED;
                    preload_started = rt_tick_get();
                    api_motor_send(&preload_mq, preload_waits, ch, MOTOR_PRETENSION);
                } else {
                    preload_finish();
                }
            } else if (tick_elapsed(rt_tick_get(), preload_started, rt_tick_from_millisecond(30000))) {
                preload_finish();
            }
        } else if (preload_waits == WAITS_FEED) {
            if (rt_mq_recv(&preload_mq, &message, sizeof(message), 0) == RT_EOK) {
                if (message.kind != WAITS_FEED)
                    return;
                ch = box_preload_slot_get();
                if (preload_off) {
                    preload_off = 0;
                    preload_finish();
                    return;
                }
                if (message.result == 0) {
                    tag_clear(ch);
                    preload_started = rt_tick_get();
                    result = preload_rfid(ch);
                    if (result == TAG_MOVED) {
                        LOG_W("PRE", "rfid read fail repeat\n");
                        result = preload_rfid(ch);
                    }
                    if (hub_det_get() != 0) {
                        mq_empty(&message);
                        api_motor_send(&preload_mq, preload_waits, ch, MOTOR_BACK_HUB_ALL);
                        rt_mq_recv(&preload_mq, &message, sizeof(message), 10000);
                    }
                    if (preload_state == ASKED_RUNS) {
                        if (result == TAG_MOVED || result == 0)
                            preload_result = 0;
                        else
                            preload_result = result;
                    } else {
                        box_fault_set(1 << ch, 3);
                    }
                    preload_finish();
                } else if (preload_retries <= 1) {
                    preload_retries++;
                    api_motor_send(&preload_mq, preload_waits, ch, MOTOR_PRETENSION);
                } else {
                    preload_finish();
                }
            } else if (tick_elapsed(rt_tick_get(), preload_started, rt_tick_from_millisecond(10000))) {
                preload_finish();
            }
        }
        return;
    }
    if (box_mode_get() == BOX_ERROR) {
        uint8_t slot = box_error_slot();
        uint8_t mask;

        if (slot >= SLOTS)
            return;
        mask = hub_det_get();
        mask |= box_loaded_get();
        if (mask >> slot & 1)
            return;
        LOG_I("PRE", "no filament:error switched to the idle");
        box_mode_set(BOX_IDLE);
    }
}

static void preload_thread_entry(void *arg)
{
    uint8_t mode;

    if (tag_init() != 0) {
        box_flags.reader[0] = 1;
        box_flags.reader[1] = 1;
    }
    queue_empty();
    detect_mask = feed_det_get();
    box_loaded_set(detect_mask);
    rt_timer_start(&detect_timer);
    for (;;) {
        rt_thread_mdelay(10);
        mode = test_mode_get();
        if (mode == 0 || mode == 11 || mode == 20) {
            preload_task();
            tag_track_step();
        }
    }
}

void preload_done_clear(void)
{
    preload_state = ASKED_NONE;
}

uint8_t preload_done(uint8_t *result)
{
    if (preload_state == ASKED_DONE) {
        if (result)
            *result = preload_result;
        return 1;
    }
    return 0;
}
