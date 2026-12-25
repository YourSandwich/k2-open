/* CFS Pro main board: the brushless motor of the hub, timer 1's channel 0 and its speed signal, 0x0800e7e4-0x0800ec43
 * of cfs6_236. GPLv3. */
#include "app.h"
#include <stdlib.h>

#define ENABLE_PIN 15
#define SPEED_PIN 48
#define DIRECTION_PIN 49
#define PERIOD_NS 50000
#define STALL_MAX 40

struct bldc {
    struct rt_timer timer;
    int32_t pulses;
    int32_t last;
    int32_t speed;
    uint8_t power;
    uint8_t still;
    uint8_t moving;
};

static struct bldc bldc_state;

static void bldc_pulse(void *arg)
{
    struct bldc *bldc = arg;

    bldc->pulses++;
}

/* Every 40 ms: how many periods the motor stood although it has power, and up to three it turned. */
static void bldc_speed_detect(void *arg)
{
    struct bldc *bldc = arg;

    bldc->speed = bldc->pulses - bldc->last;
    bldc->last = bldc->pulses;
    if (bldc->power == 0)
        return;
    if (bldc->speed == 0) {
        bldc->still++;
        bldc->moving = 0;
        if (bldc->still > STALL_MAX)
            bldc->still = STALL_MAX;
    } else {
        bldc->moving++;
        if (bldc->moving >= 3) {
            bldc->moving = 3;
            bldc->still = 0;
        }
    }
}

static void bldc_power(uint8_t power)
{
    pwm_set(1, 0, PERIOD_NS, PERIOD_NS + power * PERIOD_NS / -255);
    pwm_enable(1, 0, 0, power != 0);
    bldc_state.power = power;
    if (power) {
        rt_timer_start(&bldc_state.timer);
    } else {
        rt_timer_stop(&bldc_state.timer);
        bldc_state.still = 0;
        bldc_state.moving = 0;
        bldc_state.speed = 0;
    }
}

void bldc_init(void)
{
    bldc_state.pulses = 0;
    bldc_state.last = 0;
    bldc_state.power = 0;
    bldc_state.still = 0;
    bldc_state.moving = 0;
    rt_pin_mode(DIRECTION_PIN, PIN_OUTPUT);
    rt_pin_write(DIRECTION_PIN, 1);
    rt_pin_mode(ENABLE_PIN, PIN_OUTPUT);
    rt_pin_write(ENABLE_PIN, 1);
    rt_pin_mode(SPEED_PIN, PIN_INPUT);
    pin_irq_attach(SPEED_PIN, bldc_pulse, &bldc_state);
    pin_irq_enable(SPEED_PIN, PIN_FALLING);
    pwm_init(1, 0, PERIOD_NS);
    pwm_enable(1, 0, 0, 0);
    rt_timer_init(&bldc_state.timer, "bldc_speed_detect", bldc_speed_detect, &bldc_state, rt_tick_from_millisecond(40),
                  RT_TIMER_FLAG_PERIODIC | RT_TIMER_FLAG_SOFT_TIMER);
}

void bldc_feed(uint8_t power)
{
    rt_pin_write(ENABLE_PIN, 0);
    rt_pin_write(DIRECTION_PIN, 1);
    bldc_power(power);
}

void bldc_back(uint8_t power)
{
    rt_pin_write(ENABLE_PIN, 0);
    rt_pin_write(DIRECTION_PIN, 0);
    bldc_power(power);
}

void bldc_stop(void)
{
    rt_pin_write(ENABLE_PIN, 1);
    bldc_power(0);
}

static int bldc(int argc, char **argv)
{
    if (argc == 2) {
        if (strcmp(argv[1], "init") == 0) {
            bldc_init();
            log_printf(0, "motor bldc init\n");
            return 0;
        }
        if (strcmp(argv[1], "stop") == 0) {
            int32_t pulses = bldc_state.pulses;
            rt_tick_t start = rt_tick_get();

            bldc_stop();
            log_printf(0, "stop pulse=%d, tick=%d\n", bldc_state.pulses, rt_tick_get());
            log_printf(0, "stop diff pulse=%d, time=%d\n", bldc_state.pulses - pulses, rt_tick_get() - start);
            return 0;
        }
    } else if (argc > 2) {
        if (strcmp(argv[1], "feed") == 0) {
            uint8_t speed = atoi(argv[2]);
            uint32_t time = atoi(argv[3]);
            float from = motor_odom_get(0);
            rt_tick_t tick;
            float way;

            log_printf(0, "feed odom curr=%d.%02d\n", (int)from, (int)(from * 100) % 100);
            bldc_feed(speed);
            int32_t pulses = bldc_state.pulses;
            tick = rt_tick_get();
            log_printf(0, "feed speed=%d pulse=%d, tick=%d\n", speed, pulses, tick);
            while (rt_tick_get() - tick < time)
                ;
            bldc_stop();
            tick = rt_tick_get();
            way = motor_odom_get(0) - from;
            float now = motor_odom_get(0);
            log_printf(0, "feed stop odom curr=%d.%02d\n", (int)now, (int)(now * 100) % 100);
            const char *sign = "";
            if (way < 0) {
                sign = "-";
                way = -way;
            }
            log_printf(0, "feed speed=%d odom=%s%d.%02d, tick=%d\n", speed, sign, (int)way, (int)(way * 100) % 100, tick);
            return 0;
        }
        if (strcmp(argv[1], "back") == 0) {
            int speed = (uint8_t)atoi(argv[2]);
            uint32_t time = atoi(argv[3]);

            bldc_back(speed);
            int32_t pulses = bldc_state.pulses;
            rt_tick_t start = rt_tick_get();
            log_printf(0, "back speed=%d pulse=%d, tick=%d\n", speed, pulses, start);
            while (rt_tick_get() - start < time)
                ;
            bldc_stop();
            log_printf(0, "back speed=%d pulse=%d, tick=%d\n", speed, pulses, rt_tick_get());
            return 0;
        }
    }
    log_printf(0, "Usage: \n");
    log_printf(0, "bldc <init>  --motor bldc init\n");
    log_printf(0, "bldc <stop>\n");
    log_printf(0, "bldc <feed> <speed> <time,ms>\n");
    log_printf(0, "bldc <back> <speed> <time,ms\n");
    return 0;
}
CONSOLE_COMMAND(bldc, "bldc [init/stop/feed/back] [speed]");

/* Whether the motor stands although it has power: 1.28 s when it feeds, 1.4 s when it pulls back. */
uint8_t bldc_stalled(uint8_t feeding)
{
    if (bldc_state.power == 0)
        return 0;
    if (feeding)
        return bldc_state.still > 31;
    return bldc_state.still > 34;
}

int32_t bldc_pulses(void)
{
    return bldc_state.pulses;
}

/* Self test: runs the motor, true when it stands. */
uint8_t bldc_test_run(uint8_t feeding, uint32_t ms)
{
    if (feeding == 1)
        bldc_feed(80);
    else
        bldc_back(80);
    rt_thread_mdelay(ms);
    return bldc_state.speed == 0;
}

/* Self test: holds the motor, true when it still turns. */
uint8_t bldc_test_stop(void)
{
    rt_pin_write(ENABLE_PIN, 1);
    rt_thread_mdelay(300);
    return bldc_state.speed != 0;
}
