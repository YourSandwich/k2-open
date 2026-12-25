/* cfs0 app: the hub motor's timed runs and MS3791 shell test, the detooth run, the back-off that stores the wheel's
 * rest position, the buffer events and their pin interrupts, the host's hub command, the feeds (buffer full, odometer
 * still, a distance, a start judged by the wheel), and the slot outputs set with a forward or reverse hub run. */
#include "app_l3up.h"

#define HUB_CREEP_SPEED 1
#define HUB_FULL_SPEED 255
#define HUB_CHECK_SPEED 0x50
#define HUB_RAMP_STEPS 40
#define HUB_RAMP_STEP 5
#define HUB_REPLY_CMD 7
#define HUB_REPLY_DONE 0
#define HUB_REPLY_UNKNOWN_OP 1
#define HUB_REPLY_STATE 3
#define DETOOTH_SETTLE_MS 3200
#define FEED_BUFFER_INDEX 1
#define FEED_FULL_CHECK_MS 15
#define FEED_FULL_WAIT_MS 3000
#define SLOT_OUTPUT_SAVE 0xff
#define OUTPUTS_AND_HUB 0
#define OUTPUTS_ONLY 1
#define HUB_ONLY 2
#define FEED_BUFFER_TIMEOUT 13
#define FEED_MAX_MM 3000.0f
#define FEED_STILL_MM 0.01f
#define FEED_POLLS 1250u
#define FEED_POLL_MS 20
#define FEED_STILL_POLLS 25u
#define DIST_STILL_POLLS 100u
#define FEED_TOO_FAR 11
#define SLOT_ON_SETTLE_MS 200
#define BUFFER_BACK_INDEX 0
#define BUFFER_BACK_WAIT_MS 5000
#define BACK_TIMEOUT 19
#define JUDGE_TRIES 3
#define JUDGE_MS 1000
#define JUDGE_MOVED_MM 5.0f
#define JUDGE_RETRY_MODE 1
#define JUDGE_RETRIES 3
#define JUDGE_BACK_MS 500
#define JUDGE_FAILED 10
#define PIN_IRQ_DISABLE 0
#define PIN_IRQ_ENABLE 1

static void hub_drive(int dir, uint16_t speed)
{
    if (dir == 0)
        hub_forward(speed);
    else
        hub_reverse(speed);
}

/* last_ms: the time it took before, which stock hands over and nothing reads. */
void hub_run_until_idle(int dir, uint32_t last_ms)
{
    (void)last_ms;
    hub_drive(dir, HUB_CREEP_SPEED);
    while (buffer_status() != 0)
        rt_thread_mdelay(1);
    hub_stop();
    rt_thread_mdelay(2000);
}

void hub_ramp_down(int dir)
{
    hub_drive(dir, HUB_FULL_SPEED);
    rt_thread_mdelay(6100);
    for (uint8_t i = 0; i < HUB_RAMP_STEPS; i++) {
        hub_drive(dir, (uint16_t)(HUB_FULL_SPEED - HUB_RAMP_STEP * i));
        rt_thread_mdelay(20);
    }
    hub_stop();
    rt_thread_mdelay(1000);
}

int hub_spin_check(int dir, int32_t ms)
{
    hub_drive(dir, HUB_CHECK_SPEED);
    rt_thread_mdelay(ms);
    return hub_rps_abs() == 0;
}

void buffer_free_event(void *args)
{
    (void)args;
    hub_forward(g_speeds.hub_forward);
    rt_kprintf("[%d]buffer free!\n", rt_tick_get());
    g_buffer_state.free = 1;
    g_buffer_state.at_01 = 1;
    g_buffer_state.free_count++;
}

void buffer_full_event(void *args)
{
    (void)args;
    g_buffer_state.free = 0;
    g_buffer_state.free_count = 0;
    rt_kprintf("buffer full!\n");
    hub_stop();
}

void buffer_irq_off(void)
{
    rt_pin_irq_enable(BUF_LIMIT_2_PIN, PIN_IRQ_DISABLE);
    rt_pin_irq_enable(BUF_LIMIT_1_PIN, PIN_IRQ_DISABLE);
    g_buffer_state.free = 0;
    g_buffer_state.free_count = 0;
}

void buffer_irq_on(void)
{
    rt_pin_irq_enable(BUF_LIMIT_2_PIN, PIN_IRQ_ENABLE);
    rt_pin_irq_enable(BUF_LIMIT_1_PIN, PIN_IRQ_ENABLE);
    g_buffer_state.free_count = 0;
}

void hub_command(int op)
{
    if (g_box.state != 0) {
        reply_frame_send(HUB_REPLY_CMD, HUB_REPLY_STATE, &g_box.state, 1);
        return;
    }
    const struct speeds *speeds = g_speed_params;
    if (op == 1) {
        hub_forward(speeds->hub_forward);
    } else if (op == 2) {
        hub_reverse(speeds->hub_back);
    } else if (op == 0) {
        hub_stop();
    } else {
        reply_frame_send(HUB_REPLY_CMD, HUB_REPLY_UNKNOWN_OP, NULL, 0);
        return;
    }
    reply_frame_send(HUB_REPLY_CMD, HUB_REPLY_DONE, NULL, 0);
}

void detooth_hub_run(void)
{
    hub_forward(g_feed_speeds->hub_feed);
    hub_load_watch(1);
    rt_thread_mdelay(DETOOTH_SETTLE_MS);
    while (detooth_at_02_is_1())
        rt_thread_mdelay(10);
    hub_load_reset();
    hub_load_watch(0);
    hub_stop();
}

void filament_back_until_still(void)
{
    float pos = 0.0f;
    float prev;
    int8_t slot = -1;

    do {
        slot++;
        if (slot >= CFS_SLOTS)
            slot = 0;
        rt_thread_mdelay(1);
    } while (hub_input_read((uint8_t)slot) != 0);
    hub_forward(HUB_FULL_SPEED);
    do
        rt_thread_mdelay(1);
    while (hub_input_read((uint8_t)slot) == 0);
    hub_stop();
    wheel_zero();
    hub_reverse(HUB_FULL_SPEED);
    do {
        prev = pos;
        rt_thread_mdelay(20);
        pos = wheel_mm();
    } while (prev != pos);
    hub_stop();
    g_test_state.pos = pos;
}

void ms3791_time_test(int argc, char **argv)
{
    if (argc != 4) {
        rt_kprintf("MS3791_time_test [dir] [speed] [time_ms]\n");
        return;
    }
    uint8_t dir = (uint8_t)atoi(argv[1]);
    if (dir > 1) {
        rt_kprintf("dir is 0 or 1\n");
        return;
    }
    uint16_t speed = (uint16_t)atoi(argv[2]);
    if (speed > HUB_FULL_SPEED) {
        rt_kprintf("speed is between 0 to 255\n");
        return;
    }
    int ms = atoi(argv[3]);
    rt_kprintf("MS3791_time_test dir = %d speed = %d time_ms = %d\n", dir, speed, ms);
    float start = wheel_mm();
    if (dir)
        hub_reverse(speed);
    else
        hub_forward(speed);
    rt_thread_mdelay(ms);
    hub_stop();
    float moved = __builtin_fabsf(start - wheel_mm());
    rt_kprintf("move position = %d.%02dmm\n", (int)moved, hundredths(moved));
}

int feed_until_buffer_full(void)
{
    if (buffer_wait(FEED_BUFFER_INDEX, FEED_FULL_CHECK_MS) != 0) {
        hub_forward(g_stage_speeds->hub_forward);
        int timed_out = buffer_wait(FEED_BUFFER_INDEX, FEED_FULL_WAIT_MS);
        hub_stop();
        if (timed_out) {
            rt_kprintf("\033[33m[W/feed] ");
            rt_kprintf("feeding timeout, buffer not full\n");
            rt_kprintf("\033[0m\n");
            return FEED_BUFFER_TIMEOUT;
        }
    }
    rt_kprintf("\033[32m[I/feed] ");
    rt_kprintf("feeding stop, buffer full\n");
    rt_kprintf("\033[0m\n");
    return 0;
}

int slot_off_hub_forward(uint8_t slot, uint8_t save, uint16_t speed)
{
    g_cmd_flags.at_03 = 0;
    slot_output_set(slot, 0, save);
    hub_forward(speed);
    return 0;
}

void slot_outputs_hub_set(uint8_t on, int dir, int mode)
{
    if (mode == OUTPUTS_AND_HUB || mode == OUTPUTS_ONLY)
        for (uint8_t slot = 0; slot < CFS_SLOTS; slot++)
            slot_output_set(slot, on, SLOT_OUTPUT_SAVE);
    if (mode == OUTPUTS_AND_HUB || mode == HUB_ONLY)
        hub_drive(dir, HUB_FULL_SPEED);
}

static float feed_start(void)
{
    hub_forward(g_feed_speeds->hub_feed);
    float start = wheel_mm();
    slot_led_set(g_slot_sel.fed, 0);
    return start;
}

int feed_until_odometer_still(void)
{
    float start = feed_start(), prev = start;
    uint32_t still = 0;

    for (uint32_t i = 0; i < FEED_POLLS; i++) {
        rt_thread_mdelay(FEED_POLL_MS);
        float now = wheel_mm();
        if (float_bits(start - now) > float_bits(FEED_MAX_MM)) {
            hub_stop();
            return FEED_TOO_FAR;
        }
        if (float_bits(prev - now) >= float_bits(FEED_STILL_MM))
            still = 0;
        else if (++still >= FEED_STILL_POLLS)
            break;
        prev = now;
    }
    rt_kprintf("feeding stop, odometer not change\n");
    hub_stop();
    return 0;
}

/* Stock counts down with a post-decrement: 255 when no try moved, 0 when only the last one did. */
static uint8_t feed_judge(float start)
{
    uint8_t left = JUDGE_TRIES;

    while (left-- != 0) {
        rt_kprintf("Judge attempt: %d\n", left);
        rt_thread_mdelay(JUDGE_MS);
        if (float_bits(start - wheel_mm()) >= float_bits(JUDGE_MOVED_MM))
            break;
    }
    return left;
}

int feed_start_judge(int mode)
{
    slot_led_set(g_slot_sel.fed, 0);
    float start = wheel_mm();
    uint8_t left;

    if (mode != JUDGE_RETRY_MODE) {
        hub_forward(g_feed_speeds->hub_forward);
        left = feed_judge(start);
        if (left == 0) {
            hub_stop();
            return JUDGE_FAILED;
        }
        rt_kprintf("sec remaining: %d\n", left);
        return feed_until_odometer_still();
    }
    uint8_t retry;
    for (retry = 0; retry < JUDGE_RETRIES; retry++) {
        rt_kprintf("Retry attempt: %d\n", retry);
        hub_reverse(g_feed_speeds->hub_back);
        rt_thread_mdelay(JUDGE_BACK_MS);
        hub_forward(g_feed_speeds->hub_forward);
        left = feed_judge(start);
        if (left != 0) {
            rt_kprintf("sec remaining: %d\n", left);
            break;
        }
    }
    if (retry == JUDGE_RETRIES) {
        hub_stop();
        return JUDGE_FAILED;
    }
    return feed_until_odometer_still();
}

int feed_distance(int arg0, uint32_t mm)
{
    (void)arg0; /* stock never reads its first argument */
    float start = feed_start(), prev = start;
    float target = (float)mm;
    uint32_t still = 0;

    if (float_bits(target) > float_bits(FEED_MAX_MM))
        target = FEED_MAX_MM;
    for (uint32_t i = 0; i < FEED_POLLS; i++) {
        rt_thread_mdelay(FEED_POLL_MS);
        float now = wheel_mm();
        if (start - now > target) {
            rt_kprintf("feeding dist arrival\n");
            hub_stop();
            return 0;
        }
        if (float_bits(prev - now) >= float_bits(FEED_STILL_MM))
            still = 0;
        else if (++still >= DIST_STILL_POLLS)
            break;
        prev = now;
    }
    rt_kprintf("feeding stop, odometer not change\n");
    hub_stop();
    return 0;
}

int slot_on_hub_reverse(uint8_t slot, uint16_t speed, uint8_t save)
{
    g_cmd_flags.at_03 = 0;
    slot_output_apply(slot, 1);
    hub_reverse(speed);
    rt_thread_mdelay(SLOT_ON_SETTLE_MS);
    slot_output_set(slot, 1, save);
    return 0;
}

int slot_back_until_buffer(uint8_t slot)
{
    slot_led_set(slot, 0);
    slot_output_apply(slot, 1);
    hub_reverse(g_feed_speeds->hub_back);
    int timed_out = buffer_wait(BUFFER_BACK_INDEX, BUFFER_BACK_WAIT_MS);
    hub_stop();
    return timed_out ? BACK_TIMEOUT : 0;
}
