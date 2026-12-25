/* CFS Pro main board: the thread that moves filament, 0x08004ef0-0x08006a6f of cfs6_236. Each slot has a feeder motor,
 * all share the hub's motor; a wheel behind the hub measures the way in mm. GPLv3. */
#include "app.h"
#include "bus.h"
#include <stdlib.h>

#define FULL_POWER 255
#define HUB_SPEED 120
#define HUB_BACK_SPEED 80
#define SPEED_STEP_START 80

static struct odom motor_odom = {.pin = 52};

static struct rt_messagequeue motor_mq;
static uint8_t motor_mq_pool[1024];
static struct rt_thread api_motor_thread;
static uint8_t api_motor_thread_stack[2048];

#define PASSED(start, ms) tick_elapsed(rt_tick_get(), start, rt_tick_from_millisecond(ms))
#define WHOLE(value) (uint32_t)(value)
#define HUNDREDTHS(value) (uint32_t)((value) * 100) % 100

float odom_now(void)
{
    float way;

    rt_enter_critical();
    way = odom_get(&motor_odom);
    rt_exit_critical();
    return way;
}

/* Runs hub and feeder for a way in mm; the answer comes back in the queue given. */
int api_motor_send_run(struct rt_messagequeue *reply, uint16_t kind, uint8_t ch, uint8_t feed, uint8_t speed,
                        uint16_t way)
{
    struct motor_message message = {0};

    message.reply = reply;
    message.action = feed == 1 ? MOTOR_FEED : MOTOR_BACK;
    message.ch = ch;
    message.speed = speed;
    message.result = 0;
    message.way = way;
    message.kind = kind;
    message.ms = 0;
    return rt_mq_send_wait(&motor_mq, &message, sizeof(message), 0);
}

int api_motor_send(struct rt_messagequeue *reply, uint16_t kind, uint8_t ch, uint8_t action)
{
    struct motor_message message = {0};

    message.reply = reply;
    message.action = action;
    message.ch = ch;
    message.speed = 0;
    message.result = 0;
    message.kind = kind;
    message.ms = 0;
    return rt_mq_send_wait(&motor_mq, &message, sizeof(message), 0);
}

int api_motor_send_wind(struct rt_messagequeue *reply, uint16_t kind, uint8_t ch, uint8_t speed, uint32_t ms)
{
    struct motor_message message = {0};

    message.reply = reply;
    message.action = MOTOR_WIND;
    message.ch = ch;
    message.speed = speed;
    message.result = 0;
    message.kind = kind;
    message.ms = ms;
    return rt_mq_send_wait(&motor_mq, &message, sizeof(message), 0);
}

void api_motor_msg_response(struct rt_messagequeue *reply, uint16_t kind, uint8_t ch, uint8_t result)
{
    if (!reply)
        return;
    struct motor_message message = {0};
    message.reply = RT_NULL;
    message.action = MOTOR_DONE;
    message.ch = ch;
    message.result = result;
    message.kind = kind;
    if (rt_mq_send_wait(reply, &message, sizeof(message), 0) != RT_EOK)
        LOG_W("MT", "%s send fail", __func__);
}

void motor_handle(const struct motor_message *message);

static void motor_thread_entry(void *arg)
{
    struct motor_message message;

    bldc_init();
    bdc_init();
    buffer_init();
    det_init();
    odom_init(&motor_odom);
    LOG_I("MT", "%s tick=%d end", __func__, rt_tick_get());
    while (1) {
        if (rt_mq_recv(&motor_mq, &message, sizeof(message), 10) == RT_EOK)
            motor_handle(&message);
        if (buffer_ran_empty() && box_printing_get()) {
            uint8_t ch = box_feed_slot_get();

            if (ch < SLOTS) {
                uint8_t loaded = box_loaded_get();

                if (api_motor_print_to_buffer_full(ch) && loaded >> ch & 1) {
                    box_error_set(ch, 82);
                    LOG_W("MT", "printing:ch[%d] errror=0x%x !!", ch, 82);
                }
            }
        }
        rt_thread_mdelay(2);
    }
}

void api_motor_thread_init(void)
{
    rt_mq_init(&motor_mq, "mq_mot", motor_mq_pool, sizeof(struct motor_message), sizeof(motor_mq_pool),
               RT_IPC_FLAG_FIFO);
    rt_thread_init(&api_motor_thread, "motor", motor_thread_entry, RT_NULL, api_motor_thread_stack, sizeof(api_motor_thread_stack), 3, 10);
    rt_thread_startup(&api_motor_thread);
}

float motor_odom_get(uint8_t ch)
{
    float way;

    rt_enter_critical();
    way = odom_get(&motor_odom);
    rt_exit_critical();
    return way;
}

void motor_odom_reset(uint8_t ch)
{
    rt_enter_critical();
    odom_reset(&motor_odom);
    rt_exit_critical();
}

void motor_direction(uint8_t ch, uint8_t forward)
{
    rt_enter_critical();
    odom_direction(&motor_odom, forward);
    rt_exit_critical();
}

void feeder_forward(uint8_t ch, uint8_t power)
{
    rt_enter_critical();
    bdc_run(ch, 1, power);
    rt_exit_critical();
}

void feeder_backward(uint8_t ch, uint8_t power)
{
    rt_enter_critical();
    bdc_run(ch, 0, power);
    rt_exit_critical();
}

void feeder_stop(uint8_t ch)
{
    rt_enter_critical();
    bdc_run(ch, 0, 0);
    rt_exit_critical();
}

/* How long a way takes at a speed: at 50 the hub moves so many mm in a second. */
static uint32_t way_ms(uint32_t way, uint8_t speed, uint32_t rate)
{
    return speed ? way * 1000 / rate * 50 / speed : 0;
}

/* Winds a slot's filament back onto its spool. */
uint8_t feeder_wind(uint8_t ch, uint8_t power, uint32_t ms)
{
    rt_tick_t start;

    if (ch >= SLOTS)
        return MOTOR_BAD_CH;
    power = power ? power : FULL_POWER;
    ms = ms ? ms : 1000;
    start = rt_tick_get();
    feeder_backward(ch, power);
    while (!PASSED(start, ms)) {
        if (box_abort_get()) {
            feeder_stop(ch);
            return 0;
        }
        rt_thread_mdelay(1);
    }
    rt_thread_mdelay(250);
    feeder_stop(ch);
    return 0;
}

void hub_forward(uint8_t power)
{
    rt_enter_critical();
    bldc_feed(power);
    rt_exit_critical();
}

/* From above 120 the motor starts in two steps. */
void hub_forward_soft(uint8_t power)
{
    if (power > HUB_SPEED) {
        hub_forward(SPEED_STEP_START);
        rt_thread_mdelay(80);
    }
    hub_forward(power);
}

void hub_backward(uint8_t power)
{
    rt_enter_critical();
    bldc_back(power);
    rt_exit_critical();
}

void hub_stop(void)
{
    rt_enter_critical();
    bldc_stop();
    rt_exit_critical();
}

void api_motor_abort_all(void)
{
    struct motor_message message;

    LOG_W("MT", "%s", __func__);
    for (uint8_t i = 0; i < SLOTS; i++)
        feeder_stop(i);
    hub_stop();
    while (rt_mq_recv(&motor_mq, &message, sizeof(message), 0) == RT_EOK)
        ;
}

/* A slot can feed when it has filament and no other one stands in the hub. */
uint8_t slot_check(uint8_t ch)
{
    if (ch >= SLOTS)
        return MOTOR_BAD_CH;
    if (!(feed_det_get() >> ch & 1))
        return MOTOR_NO_FILAMENT;
    if (hub_det_read() & ~(1 << ch))
        return MOTOR_HUB_TAKEN;
    return 0;
}

/* Pushes a slot's filament into the hub until the hub's gear has it: 50 mm forward, a jerk back at the feeder, then
 * 40 mm without the feeder. */
uint8_t api_motor_feed_hub_gear(uint8_t ch)
{
    uint8_t result = MOTOR_NOT_AT_HUB;
    rt_tick_t start;

    if (ch >= SLOTS)
        return MOTOR_BAD_CH;
    start = rt_tick_get();
    feeder_forward(ch, FULL_POWER);
    while (!PASSED(start, 8000)) {
        if (hub_det_has(ch)) {
            rt_thread_mdelay(10);
            if (hub_det_has(ch)) {
                result = 0;
                break;
            }
        }
        rt_thread_mdelay(20);
    }
    if (result) {
        feeder_stop(ch);
        return result;
    }

    float from = odom_now();
    rt_tick_t begin = rt_tick_get();
    motor_direction(ch, 1);
    hub_forward(HUB_SPEED);
    result = MOTOR_BLOCKED;
    while (!PASSED(begin, 8000)) {
        if (odom_now() - from >= 50) {
            result = 0;
            break;
        }
        rt_thread_mdelay(10);
    }
    if (result == 0) {
        hub_stop();
        feeder_stop(ch);
        rt_thread_mdelay(100);
        rt_thread_mdelay(100);
        feeder_backward(ch, FULL_POWER);
        rt_thread_mdelay(8);
        feeder_stop(ch);
        hub_forward(HUB_SPEED);
        rt_tick_t jerk = rt_tick_get();
        float after = odom_now();
        uint8_t held = 0;
        while (!PASSED(jerk, 2000)) {
            if (odom_now() - after >= 40) {
                held = 1;
                break;
            }
            rt_thread_mdelay(10);
        }
        if (!held) {
            rt_thread_mdelay(100);
            LOG_W("MT", "%s tooth loss fail", __func__);
            feeder_forward(ch, FULL_POWER);
            rt_thread_mdelay(30);
        }
    }
    feeder_stop(ch);
    hub_stop();
    return result;
}

uint8_t api_motor_feed_det(uint8_t ch)
{
    rt_tick_t start;
    uint8_t result = MOTOR_NOT_AT_HUB;

    if (ch >= SLOTS)
        return MOTOR_BAD_CH;
    start = rt_tick_get();
    feeder_forward(ch, FULL_POWER);
    while (!PASSED(start, 8000)) {
        if (hub_det_has(ch)) {
            rt_thread_mdelay(10);
            if (hub_det_has(ch)) {
                result = 0;
                break;
            }
        }
        rt_thread_mdelay(20);
    }
    feeder_stop(ch);
    return result;
}

/* The feeder helps when the filament has stood for 2.5 s. */
enum { ASSIST_NEVER, ASSIST_RUNS, ASSIST_DONE };

uint8_t api_motor_feed_to_buffer_full(uint8_t ch, uint8_t speed, uint32_t way)
{
    rt_tick_t start;
    rt_tick_t tick;
    rt_tick_t assist_start;
    uint32_t limit;
    float from;
    float last;
    rt_tick_t *assist_from = &assist_start;     /* the pointer decides two stack slots */
    uint8_t retries = 3;
    uint8_t still = 0;
    uint8_t assist = ASSIST_NEVER;
    uint8_t result = MOTOR_TIMEOUT;

    if (ch >= SLOTS)
        return MOTOR_BAD_CH;
    limit = way_ms(way, speed, 25) + 4000;
    limit = limit < 5000 ? 5000 : limit;
    from = odom_now();
    start = rt_tick_get();
    motor_direction(ch, 1);
    hub_forward_soft(speed);
    last = from;
    tick = start;
    while (!PASSED(start, limit)) {
        rt_thread_mdelay(10);
        float now = odom_now();
        float moved = now - from;
        float need = way;
        if (moved >= need) {
            result = 0;
            break;
        }
        if (buffer_read() == BUFFER_FULL) {
            rt_thread_mdelay(10);
            if (buffer_read() == BUFFER_FULL) {
                result = 0;
                break;
            }
        }
        if (bldc_stalled(1)) {
            LOG_W("MT", "hub stalling!");
            hub_stop();
            rt_thread_mdelay(100);
            if (retries == 0) {
                result = MOTOR_STALLED;
                break;
            }
            retries--;
            hub_forward_soft(speed);
        }
        if (PASSED(tick, 100)) {
            tick = rt_tick_get();
            if (now - last < 1.0f) {
                if (assist == ASSIST_NEVER && still >= 25 && !bldc_stalled(1) && feed_det_get() & 1 << ch) {
                    hub_stop();
                    rt_thread_mdelay(100);
                    LOG_W("MT", "%s feeder start!", __func__);
                    hub_forward_soft(speed);
                    feeder_forward(ch, FULL_POWER);
                    assist_start = rt_tick_get();
                    assist = ASSIST_RUNS;
                }
                still++;
                if (still > 50) {
                    LOG_W("MT", "%s hub block! odom=%d.%02d moved=%d.%02d cnt=%d stall=%d spd=%d", __func__, WHOLE(now),
                          HUNDREDTHS(now), WHOLE(moved), HUNDREDTHS(moved), still, bldc_stalled(1), speed);
                    break;
                }
            } else {
                still = 0;
            }
            last = now;
        }
        if (assist == ASSIST_RUNS && (PASSED(*assist_from, 1500) || slack_read() == SLACK_LOOSE)) {
            feeder_stop(ch);
            assist = ASSIST_DONE;
        }
    }
    hub_stop();
    if (assist == ASSIST_RUNS)
        feeder_stop(ch);
    return result;
}

/* While the printer prints: refills the buffer, 120 mm at most. */
uint8_t api_motor_print_to_buffer_full(uint8_t ch)
{
    rt_tick_t start;
    rt_tick_t tick;
    rt_tick_t assist_start;
    uint8_t still = 0;
    uint8_t assist = ASSIST_NEVER;
    uint8_t retries = 3;
    float from;
    float last;
    uint8_t result = MOTOR_TIMEOUT;

    if (ch >= SLOTS)
        return MOTOR_BAD_CH;
    from = odom_now();
    start = rt_tick_get();
    motor_direction(ch, 1);
    hub_forward(HUB_SPEED);
    last = from;
    tick = start;
    while (!PASSED(start, 5000)) {
        rt_thread_mdelay(10);
        float now = odom_now();
        float moved = now - from;
        if (moved >= 120) {
            result = 0;
            break;
        }
        if (!box_printing_get()) {
            result = 0;
            break;
        }
        if (buffer_read() == BUFFER_FULL) {
            rt_thread_mdelay(10);
            if (buffer_read() == BUFFER_FULL) {
                result = 0;
                break;
            }
        }
        if (bldc_stalled(1)) {
            LOG_W("MT", "hub stalling!");
            hub_stop();
            rt_thread_mdelay(100);
            if (retries == 0) {
                result = MOTOR_STALLED;
                break;
            }
            retries--;
            hub_forward(HUB_SPEED);
        }
        if (PASSED(tick, 100)) {
            tick = rt_tick_get();
            if (now - last < 1.0f) {
                still++;
                if (assist == ASSIST_NEVER && still >= 25 && !bldc_stalled(1) && feed_det_get() & 1 << ch) {
                    hub_stop();
                    rt_thread_mdelay(100);
                    LOG_W("MT", "%s feeder start!", __func__);
                    feeder_forward(ch, FULL_POWER);
                    hub_forward(HUB_SPEED);
                    assist_start = rt_tick_get();
                    assist = ASSIST_RUNS;
                }
                if (still > 50) {
                    LOG_W("MT", "%s hub block! odom=%d.%02d moved=%d.%02d cnt=%d stall=%d spd=%d", __func__, WHOLE(now),
                          HUNDREDTHS(now), WHOLE(moved), HUNDREDTHS(moved), still, bldc_stalled(1), HUB_SPEED);
                    break;
                }
            } else {
                still = 0;
            }
            last = now;
        }
        if (assist == ASSIST_RUNS) {
            if (PASSED(assist_start, 1500)) {
                feeder_stop(ch);
                assist = ASSIST_DONE;
            } else if (slack_read() == SLACK_LOOSE) {
                feeder_stop(ch);
                assist = ASSIST_DONE;
            }
        }
    }
    hub_stop();
    if (assist == ASSIST_RUNS)
        feeder_stop(ch);
    if (buffer_read() != BUFFER_EMPTY && odom_now() - from >= 10)
        result = 0;
    return result;
}

uint8_t api_motor_back_to_buffer_empty(uint8_t ch)
{
    rt_tick_t start;
    float from;
    uint8_t speed = 100;
    uint8_t result = MOTOR_BUFFER_TIMEOUT;

    if (buffer_get() == BUFFER_EMPTY)
        return 0;
    motor_direction(ch, 0);
    from = odom_now();
    feeder_backward(ch, FULL_POWER);
    rt_thread_mdelay(30);
    feeder_stop(ch);
    hub_backward(speed);
    if (slack_read() == SLACK_TIGHT) {
        rt_tick_t wait = rt_tick_get();

        while (!PASSED(wait, 500)) {
            if (slack_read() != SLACK_TIGHT)
                break;
            rt_thread_mdelay(10);
        }
    }
    feeder_backward(ch, FULL_POWER);
    start = rt_tick_get();
    while (!PASSED(start, 5000)) {
        if (buffer_get() == BUFFER_EMPTY) {
            result = 0;
            break;
        }
        if (from - odom_now() > 50) {
            result = 0;
            break;
        }
        if (slack_read() == SLACK_LOOSE && speed == 100) {
            speed = 95;
            hub_backward(speed);
        }
        rt_thread_mdelay(10);
    }
    feeder_stop(ch);
    hub_stop();
    return result;
}

/* Pulls the filament out of the hub; the hub's speed follows the slack before it. When 1 m is out and the wheel stands,
 * the hub has let go and the feeder winds alone. */
uint8_t api_motor_back_hub(uint8_t ch)
{
    rt_tick_t start;
    rt_tick_t tick;
    float from;
    float last;
    float moving_from;
    float drag_from;
    uint16_t still = 0;
    uint8_t speed = HUB_BACK_SPEED;
    uint8_t moved = 0;
    uint8_t retries = 3;
    uint8_t drags = 0;
    uint8_t drag_time = 0;
    uint8_t released = 0;
    uint8_t slack;
    uint8_t result = MOTOR_BACK_TIMEOUT;

    if (ch >= SLOTS)
        return MOTOR_BAD_CH;
    motor_direction(ch, 0);
    from = odom_now();
    feeder_backward(ch, FULL_POWER);
    rt_thread_mdelay(100);
    feeder_stop(ch);
    hub_backward(HUB_BACK_SPEED);
    if (slack_read() == SLACK_TIGHT) {
        rt_tick_t wait = rt_tick_get();

        rt_thread_mdelay(100);
        while (!PASSED(wait, 500)) {
            if (slack_read() != SLACK_TIGHT)
                break;
            rt_thread_mdelay(10);
        }
    }
    feeder_backward(ch, FULL_POWER);
    start = rt_tick_get();
    last = from;
    drag_from = from;
    moving_from = from;
    tick = start;
    while (!PASSED(start, 40000)) {
        if (!hub_det_has(ch)) {
            rt_thread_mdelay(20);
            if (!hub_det_has(ch)) {
                if (!PASSED(start, 2000)) {
                    rt_thread_mdelay(20);
                    if (hub_det_has(ch))
                        continue;
                }
                goto done;
            }
        }
        if (!released && bldc_stalled(0)) {
            LOG_W("MT", "hub stalling!");
            hub_stop();
            feeder_stop(ch);
            rt_thread_mdelay(100);
            if (retries == 0) {
                result = MOTOR_BACK_STALLED;
                break;
            }
            retries--;
            hub_backward(HUB_BACK_SPEED);
            feeder_backward(ch, FULL_POWER);
            speed = HUB_BACK_SPEED;
        }
        if (PASSED(tick, 100)) {
            tick = rt_tick_get();
            float now = odom_now();
            if (last - now < 2) {
                still++;
                if (still > 30 && speed > 0 && moving_from - now < 30 && from - now >= 1000) {
                    LOG_W("MT", "%s leave odom, hub hold off (travel=%d.%02dmm)", __func__, WHOLE(from - now),
                          HUNDREDTHS(from - now));
                    hub_stop();
                    released = 1;
                    speed = 0;
                }
                drag_time = 0;
                drags = 0;
                drag_from = now;
            } else {
                still = 0;
                moved = 1;
                moving_from = now;
                if (!released) {
                    drag_time++;
                    if (drag_time >= 10) {
                        if (drag_from - now < 45) {
                            drags++;
                            if (drags >= 5) {
                                LOG_W("MT", "feeder drag!");
                                if (retries > 0) {
                                    retries--;
                                    hub_stop();
                                    feeder_stop(ch);
                                    rt_thread_mdelay(100);
                                    hub_backward(HUB_BACK_SPEED);
                                    feeder_backward(ch, FULL_POWER);
                                    speed = HUB_BACK_SPEED;
                                }
                                drags = 0;
                            }
                        } else {
                            drags = 0;
                        }
                        drag_time = 0;
                        drag_from = now;
                    }
                }
            }
            last = now;
        }
        slack = slack_read();
        if (slack == SLACK_LOOSE) {
            if (speed >= 80) {
                speed -= 10;
                hub_backward(speed);
                rt_thread_mdelay(10);
            }
        } else if (speed > 0 && speed < 100 && slack == SLACK_TIGHT) {
            speed += 5;
            hub_backward(speed);
        }
        rt_thread_mdelay(10);
    }
    goto end;
done:
    if (moved) {
        feeder_stop(ch);
        rt_thread_mdelay(200);
        feeder_forward(ch, FULL_POWER);
        rt_thread_mdelay(8);
    }
    result = 0;
end:
    feeder_stop(ch);
    hub_stop();
    odom_now();
    return result;
}

uint8_t api_motor_back_hub_all(void)
{
    uint8_t slots = hub_det_get();

    for (uint8_t i = 0; i < SLOTS; i++) {
        if (slots >> i & 1 && api_motor_back_hub(i))
            LOG_W("MT", "CH%d back hub fail!", i + 1);
    }
    if (hub_det_get()) {
        LOG_W("MT", "%s fail", __func__);
        return MOTOR_BACK_TIMEOUT;
    }
    return 0;
}

uint8_t api_motor_feed_by_distance(uint8_t ch, uint8_t speed, uint32_t way)
{
    rt_tick_t start;
    rt_tick_t tick;
    rt_tick_t assist_start;
    uint32_t limit;
    uint8_t still = 0;
    uint8_t assist = ASSIST_NEVER;
    uint8_t assists = 0;
    uint8_t retries = 5;
    float from;
    float last;
    uint8_t result = MOTOR_TIMEOUT;

    if (ch >= SLOTS)
        return MOTOR_BAD_CH;
    box_abort_set(0);
    limit = way_ms(way, speed, 32) + 2000;
    limit = limit < 5000 ? 5000 : limit;
    from = odom_now();
    start = rt_tick_get();
    motor_direction(ch, 1);
    hub_forward_soft(speed);
    last = from;
    tick = start;
    while (!PASSED(start, limit)) {
        float now = odom_now();
        float moved = now - from;
        float need = way;
        if (moved >= need) {
            result = 0;
            break;
        }
        if (bldc_stalled(1)) {
            LOG_W("MT", "hub stalling!");
            hub_stop();
            rt_thread_mdelay(100);
            if (retries == 0) {
                result = MOTOR_STALLED;
                break;
            }
            retries--;
            hub_forward_soft(speed);
        }
        if (PASSED(tick, 100)) {
            tick = rt_tick_get();
            if (now - last < 1.0f) {
                still++;
                if ((assist == ASSIST_NEVER || assist == ASSIST_DONE) && assists < 2 && !bldc_stalled(1) &&
                    still >= (assist == ASSIST_NEVER ? 25U : 15U) && feed_det_get() & 1 << ch) {
                    hub_stop();
                    rt_thread_mdelay(100);
                    if (assists > 0) {
                        if (speed > 120)
                            speed -= 40;
                        LOG_W("MT", "ch[%d] feeder re-assist %d speed=%d", ch, assists, speed);
                    }
                    hub_forward_soft(speed);
                    feeder_forward(ch, FULL_POWER);
                    assists++;
                    assist_start = rt_tick_get();
                    assist = ASSIST_RUNS;
                    still = 0;
                }
                if (still > 50) {
                    LOG_W("MT", "%s hub block! odom=%d.%02d moved=%d.%02d cnt=%d stall=%d spd=%d assist=%d", __func__,
                          WHOLE(now), HUNDREDTHS(now), WHOLE(moved), HUNDREDTHS(moved), still, bldc_stalled(1), speed,
                          assists);
                    result = MOTOR_BLOCKED;
                    break;
                }
            } else {
                still = 0;
            }
            last = now;
        }
        if (box_abort_get()) {
            box_abort_set(0);
            result = 0;
            break;
        }
        if (assist == ASSIST_RUNS && (PASSED(assist_start, 1500) || slack_read() == SLACK_LOOSE)) {
            feeder_stop(ch);
            assist = ASSIST_DONE;
        }
        rt_thread_mdelay(10);
    }
    hub_stop();
    if (assist == ASSIST_RUNS)
        feeder_stop(ch);
    return result;
}

uint8_t api_motor_back_by_distance(uint8_t ch, uint8_t speed, uint32_t way)
{
    rt_tick_t start;
    rt_tick_t tick;
    uint32_t limit;
    float from;
    float last;
    uint8_t still = 0;
    uint8_t moving = 0;
    uint8_t result = MOTOR_TIMEOUT;

    if (ch >= SLOTS)
        return MOTOR_BAD_CH;
    limit = way_ms(way, speed, 32) + 2000;
    from = odom_now();
    start = rt_tick_get();
    motor_direction(ch, 0);
    hub_backward(speed);
    feeder_backward(ch, FULL_POWER);
    last = from;
    tick = start;
    while (!PASSED(start, limit)) {
        float now = odom_now();
        float moved = from - now;
        if (moved >= way)
            goto done;
        if (!hub_det_has(ch)) {
            rt_thread_mdelay(20);
            if (!hub_det_has(ch)) {
                if (PASSED(start, 2000))
                    goto done;
                rt_thread_mdelay(20);
                if (hub_det_has(ch))
                    continue;
                goto done;
            }
        }
        if (PASSED(tick, 100)) {
            tick = rt_tick_get();
            if (last - now < 1.0f) {
                still++;
                if (still > 50) {
                    LOG_W("MT", "%s hub block! odom=%d.%02d moved=%d.%02d cnt=%d stall=%d spd=%d", __func__, WHOLE(now),
                          HUNDREDTHS(now), WHOLE(moved), HUNDREDTHS(moved), still, bldc_stalled(0), speed);
                    result = MOTOR_BACK_BLOCKED;
                    break;
                }
            } else {
                moving = 1;
                still = 0;
            }
            last = now;
        }
        rt_thread_mdelay(10);
    }
    goto end;
done:
    if (moving) {
        feeder_stop(ch);
        hub_stop();
        rt_thread_mdelay(200);
        feeder_forward(ch, FULL_POWER);
        rt_thread_mdelay(50);
    }
    result = 0;
end:
    feeder_stop(ch);
    hub_stop();
    return result;
}

/* Moves the filament's end into the hub and out again, so that the spool lies tight. */
uint8_t api_motor_pretension(uint8_t ch, uint8_t count)
{
    rt_tick_t start;

    if (ch >= SLOTS)
        return MOTOR_BAD_CH;
    for (int i = 0; i != count; i++) {
        start = rt_tick_get();
        feeder_forward(ch, FULL_POWER);
        while (!PASSED(start, 5000)) {
            if (hub_det_has(ch)) {
                rt_thread_mdelay(10);
                if (hub_det_has(ch))
                    break;
            }
            rt_thread_mdelay(20);
        }
        feeder_stop(ch);
        start = rt_tick_get();
        feeder_backward(ch, FULL_POWER);
        while (!PASSED(start, 5000)) {
            if (!hub_det_has(ch)) {
                rt_thread_mdelay(20);
                if (!hub_det_has(ch)) {
                    rt_thread_mdelay(200);
                    break;
                }
            }
            rt_thread_mdelay(20);
        }
        feeder_stop(ch);
    }
    return 0;
}

/* While a chamber dries: turns its spools a little, those whose filament stands in no printer. */
uint8_t api_motor_back_heat(uint8_t chamber)
{
    uint8_t slots = chamber == 0 ? 0x3 : 0xC;
    uint8_t loaded;

    rt_tick_get();
    loaded = box_loaded_get();
    for (uint8_t i = 0; i < SLOTS; i++) {
        uint8_t bit = 1 << i;

        if (bit & slots && !(loaded & bit))
            feeder_backward(i, FULL_POWER);
    }
    rt_thread_mdelay(80);
    for (uint8_t i = 0; i < SLOTS; i++) {
        uint8_t bit = 1 << i;

        if (slots & bit)
            feeder_stop(i);
    }
    return 0;
}

#define ANSWER(value)                                                                                                  \
    do {                                                                                                               \
        result = value;                                                                                                \
        if (message->reply)                                                                                            \
            api_motor_msg_response(message->reply, message->kind, message->ch, result);                                \
    } while (0)

void motor_handle(const struct motor_message *message)
{
    uint8_t result;

    if (!message)
        return;
    if (message->action == MOTOR_ABORT) {
        api_motor_abort_all();
        return;
    }
    if (message->ch >= SLOTS)
        return;
    switch (message->action) {
    case MOTOR_FEED:
        ANSWER(api_motor_feed_by_distance(message->ch, message->speed, message->way));
        break;
    case MOTOR_BACK:
        ANSWER(api_motor_back_by_distance(message->ch, message->speed, message->way));
        break;
    case MOTOR_FEED_HUB_CHECKED:
        result = slot_check(message->ch);
        if (result == 0)
            result = api_motor_feed_hub_gear(message->ch);
        ANSWER(result);
        break;
    case MOTOR_NOTHING:
        ANSWER(0);
        break;
    case MOTOR_FEED_BUFFER:
        ANSWER(api_motor_feed_to_buffer_full(message->ch, 180, 100));
        break;
    case MOTOR_PRINT_BUFFER:
        ANSWER(api_motor_print_to_buffer_full(message->ch));
        break;
    case MOTOR_BACK_BUFFER:
        ANSWER(api_motor_back_to_buffer_empty(message->ch));
        break;
    case MOTOR_BACK_HUB:
        ANSWER(api_motor_back_hub(message->ch));
        break;
    case MOTOR_FEED_HUB:
        ANSWER(api_motor_feed_hub_gear(message->ch));
        break;
    case MOTOR_FEED_DET:
        ANSWER(api_motor_feed_det(message->ch));
        break;
    case MOTOR_PRETENSION:
        ANSWER(api_motor_pretension(message->ch, 3));
        break;
    case MOTOR_BACK_HUB_ALL:
        ANSWER(api_motor_back_hub_all());
        break;
    case MOTOR_BACK_HEAT:
        ANSWER(api_motor_back_heat(message->ch));
        break;
    case MOTOR_WIND:
        ANSWER(feeder_wind(message->ch, message->speed, message->ms));
        break;
    default:
        ANSWER(MOTOR_BAD_CH);
        break;
    }
}

static int motor(int argc, char **argv)
{
    if (argc == 2) {
        if (strcmp(argv[1], "init") == 0) {
            bldc_init();
            bdc_init();
            log_printf(0, "motor init %s\n", "ok");
            return 0;
        }
        if (strcmp(argv[1], "odom_init") == 0) {
            odom_init(&motor_odom);
            return 0;
        }
        if (strcmp(argv[1], "odom_get") == 0) {
            float now = odom_now();

            LOG_I("MT", "odom=%d.%02d", WHOLE(now), HUNDREDTHS(now));
            return 0;
        }
        if (strcmp(argv[1], "buffer") == 0) {
            log_printf(0, "buffer sta=%d(1-FULL,2-EMPTY)\n", buffer_get());
            return 0;
        }
    } else if (argc == 3) {
        if (strcmp(argv[1], "feed_hub") == 0) {
            int ch = atoi(argv[2]);
            rt_tick_t start = rt_tick_get();

            if (ch > 0 && ch <= SLOTS) {
                int result = api_motor_feed_hub_gear(ch - 1);

                log_printf(0, "feed_hub ret:%d use tick:%d\n", result, rt_tick_get() - start);
            }
            return 0;
        }
        if (strcmp(argv[1], "feed_det") == 0) {
            int ch = atoi(argv[2]);
            rt_tick_t start = rt_tick_get();

            if (ch > 0 && ch <= SLOTS) {
                int result = api_motor_feed_det(ch - 1);

                log_printf(0, "feed_det ret:%d use tick:%d\n", result, rt_tick_get() - start);
            }
            return 0;
        }
        if (strcmp(argv[1], "back_hub") == 0) {
            int ch = atoi(argv[2]);
            rt_tick_t start = rt_tick_get();

            if (ch > 0 && ch <= SLOTS) {
                int result = api_motor_back_hub(ch - 1);

                log_printf(0, "back_hub ret:%d use tick:%d\n", result, rt_tick_get() - start);
            }
            return 0;
        }
        if (strcmp(argv[1], "back_buf") == 0) {
            int ch = atoi(argv[2]);

            if (ch > 0 && ch <= SLOTS) {
                log_printf(0, "CH%d back to buffer empty.\n", ch);
                api_motor_back_to_buffer_empty(ch - 1);
                return 0;
            }
        } else if (strcmp(argv[1], "pretension") == 0) {
            int ch = atoi(argv[2]);

            if (ch > 0 && ch <= SLOTS) {
                log_printf(0, "CH%d pretension.\n", ch);
                api_motor_pretension(ch - 1, 3);
                return 0;
            }
        } else if (strcmp(argv[1], "back_test") == 0) {
            int ch = atoi(argv[2]);

            if (ch > 0 && ch <= SLOTS) {
                uint8_t left = 100;
                float last;
                float from;

                hub_backward(80);
                rt_thread_mdelay(3000);
                feeder_backward(ch - 1, FULL_POWER);
                last = odom_now();
                from = last;
                while (left--) {
                    float now;
                    float diff;

                    rt_thread_mdelay(100);
                    now = odom_now();
                    diff = last > now ? last - now : now - last;
                    LOG_I("MT", "diff odom=%d.%02d", WHOLE(diff), HUNDREDTHS(diff));
                    last = now;
                }
                feeder_stop(ch - 1);
                hub_stop();
                from = last > from ? last - from : from - last;
                LOG_I("MT", "total diff odom=%d.%02d", WHOLE(from), HUNDREDTHS(from));
                return 0;
            }
        } else if (strcmp(argv[1], "back_test2") == 0) {
            int ch = atoi(argv[2]);

            if (ch > 0 && ch <= SLOTS) {
                uint8_t left = 100;
                float last;
                float from;

                feeder_backward(ch - 1, FULL_POWER);
                last = odom_now();
                from = last;
                while (left--) {
                    float now;
                    float diff;

                    rt_thread_mdelay(100);
                    now = odom_now();
                    diff = last > now ? last - now : now - last;
                    LOG_I("MT", "diff odom=%d.%02d", WHOLE(diff), HUNDREDTHS(diff));
                    last = now;
                }
                feeder_stop(ch - 1);
                hub_stop();
                from = last > from ? last - from : from - last;
                LOG_I("MT", "total diff odom=%d.%02d", WHOLE(from), HUNDREDTHS(from));
                return 0;
            }
        }
    } else if (argc == 4) {
        if (strcmp(argv[1], "back_heat") == 0) {
            int chamber = atoi(argv[2]);
            uint32_t count = atoi(argv[3]);

            count = count > 36 ? 36 : count;
            while (count--) {
                api_motor_back_heat(chamber);
                rt_thread_mdelay(500);
            }
            return 0;
        }
    } else if (argc > 4) {
        if (strcmp(argv[1], "feed") == 0) {
            int ch = atoi(argv[2]);
            int speed = atoi(argv[3]);
            int way = atoi(argv[4]);

            if (ch > 0 && ch <= SLOTS) {
                int32_t pulses;

                log_printf(0, "CH%d feeds at a speed of %d with a distance of %dmm.\n", ch, speed, way);
                pulses = bldc_pulses();
                api_motor_feed_by_distance(ch - 1, speed, way);
                log_printf(0, "pulse_cnt=%d\n", bldc_pulses() - pulses);
                return 0;
            }
        } else if (strcmp(argv[1], "back") == 0) {
            int ch = atoi(argv[2]);
            int speed = atoi(argv[3]);
            int way = atoi(argv[4]);

            if (ch > 0 && ch <= SLOTS) {
                log_printf(0, "CH%d backward at a speed of %d with a distance of %dmm.\n", ch, speed, way);
                api_motor_back_by_distance(ch - 1, speed, way);
                return 0;
            }
        } else if (strcmp(argv[1], "feed_buf") == 0) {
            int ch = atoi(argv[2]);
            int speed = atoi(argv[3]);
            int way = atoi(argv[4]);

            if (ch > 0 && ch <= SLOTS) {
                log_printf(0, "CH%d feed to buffer at a speed of %d with a distance of %dmm.\n", ch, speed, way);
                api_motor_feed_to_buffer_full(ch - 1, speed, way);
                return 0;
            }
        }
    }
    log_printf(0, "Usage: \n");
    log_printf(0, "motor <init>  --motor\n");
    log_printf(0, "motor <feed_hub> <ch> --feed to hub\n");
    log_printf(0, "motor <back_hub> <ch> --back to hub\n");
    log_printf(0, "motor <back_buf> <ch> --back to buffer empty\n");
    log_printf(0, "motor <feed_buf> <ch> <speed> <distance> --feed to buffer full\n");
    log_printf(0, "motor <feed> <ch> <speed> <distance> --hub feed\n");
    log_printf(0, "motor <back> <ch> <speed> <distance> --hub back\n");
    log_printf(0, "motor <odom_get>  --current value\n");
    log_printf(0, "motor <back_heat> <ch> <cnt>  --rollback ch[0,1]\n");
    return 0;
}
CONSOLE_COMMAND(motor, "motor [init/feed_hub/back_hub/feed/back/odom_get]");
