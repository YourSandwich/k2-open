/* CFS Pro main board: the four feeder motors with brushes, one bridge of two pins each, and their current,
 * 0x0800e4ac-0x0800e7e3 of cfs6_236. GPLv3. */
#include "app.h"
#include "pins.h"
#include <stdlib.h>

#define SAMPLES 5
#define ADC_VOLTS 3.3f

struct bdc {
    float volts;
    float samples[SAMPLES];
    uint8_t count;
    uint8_t at_25;
    uint8_t steady;
    uint8_t power;
};

struct motor_pins {
    uint8_t forward;
    uint8_t backward;
    uint8_t at_02;
};

static struct bdc bdc_state[SLOTS];
static struct rt_timer bdc_timer;
static struct motor_pins motor_pins[SLOTS];

static void bdc_current_detect(void *arg);

void bdc_init(void)
{
    for (int i = 0; i < SLOTS; i++) {
        motor_pins[i].forward = bdc_board[i].forward;
        motor_pins[i].backward = bdc_board[i].backward;
        rt_pin_mode(motor_pins[i].forward, PIN_OUTPUT);
        rt_pin_mode(motor_pins[i].backward, PIN_OUTPUT);
        rt_pin_write(motor_pins[i].forward, 1);
        rt_pin_write(motor_pins[i].backward, 1);
        rt_pin_mode(bdc_board[i].fault, PIN_INPUT);
    }
    memset(bdc_state, 0, sizeof(bdc_state));
    rt_timer_init(&bdc_timer, "bdc_current_detect", bdc_current_detect, RT_NULL, rt_tick_from_millisecond(10),
                  RT_TIMER_FLAG_PERIODIC | RT_TIMER_FLAG_SOFT_TIMER);
    rt_timer_start(&bdc_timer);
}

/* Both pins high brake the motor. */
void bdc_run(uint8_t ch, uint8_t forward, uint8_t power)
{
    if (ch >= SLOTS)
        return;
    if (power == 0) {
        rt_pin_write(motor_pins[ch].forward, 1);
        rt_pin_write(motor_pins[ch].backward, 1);
    } else if (forward) {
        rt_pin_write(motor_pins[ch].forward, 1);
        rt_pin_write(motor_pins[ch].backward, 0);
    } else {
        rt_pin_write(motor_pins[ch].forward, 0);
        rt_pin_write(motor_pins[ch].backward, 1);
    }
    bdc_state[ch].power = power;
}

static int bdc(int argc, char **argv)
{
    if (argc == 2) {
        if (strcmp(argv[1], "init") == 0) {
            bdc_init();
            log_printf(0, "motor bdc init\n");
            return 0;
        }
    } else if (argc > 2) {
        if (strcmp(argv[1], "feed") == 0) {
            uint8_t ch = atoi(argv[2]);
            int speed = (uint8_t)atoi(argv[3]);
            uint32_t time = atoi(argv[4]);
            rt_tick_t start;

            bdc_run(ch % SLOTS, 1, speed);
            start = rt_tick_get();
            log_printf(0, "bdc feed speed=%d tick=%d\n", speed, start);
            while (rt_tick_get() - start < time)
                ;
            bdc_run(ch % SLOTS, 1, 0);
            log_printf(0, "bdc feed speed=%d tick=%d\n", speed, rt_tick_get());
            return 0;
        }
        if (strcmp(argv[1], "back") == 0) {
            uint8_t ch = atoi(argv[2]);
            int speed = (uint8_t)atoi(argv[3]);
            uint32_t time = atoi(argv[4]);
            rt_tick_t start;

            bdc_run(ch % SLOTS, 0, speed);
            start = rt_tick_get();
            log_printf(0, "bdc back speed=%d tick=%d\n", speed, start);
            while (rt_tick_get() - start < time)
                ;
            bdc_run(ch % SLOTS, 1, 0);
            log_printf(0, "bdc feed speed=%d tick=%d\n", speed, rt_tick_get());
            return 0;
        }
        if (strcmp(argv[1], "stop") == 0) {
            uint8_t ch = atoi(argv[2]);
            rt_tick_t start = rt_tick_get();
            rt_tick_t stopped;

            bdc_run(ch % SLOTS, 1, 0);
            stopped = rt_tick_get();
            log_printf(0, "bdc stop tick=%d, use tick=%d\n", stopped, rt_tick_get() - start);
            return 0;
        }
    }
    log_printf(0, "Usage: \n");
    log_printf(0, "bdc <init>  --motor bldc init\n");
    log_printf(0, "bdc <stop> <ch> --ch=0~3\n");
    log_printf(0, "bdc <feed> <ch> <speed> <time> --ch=0~3,speed=0~255\n");
    log_printf(0, "bdc <back> <ch> <speed> <time> --ch=0~3,speed=0~255\n");
    return 0;
}
CONSOLE_COMMAND(bdc, "bdc [init/stop/feed/back] [ch] [speed]");

float bdc_volts(uint8_t ch)
{
    uint8_t channel;
    uint32_t value;

    if (ch >= SLOTS)
        return 0;
    channel = bdc_board[ch].adc_channel;
    rt_enter_critical();
    adc_start(0, channel);
    value = adc_read(0, channel);
    adc_stop(0);
    rt_exit_critical();
    return value * ADC_VOLTS / 4096;
}

/* Steady means that five readings in a row lie within 50 mV. */
static void bdc_current_detect(void *arg)
{
    for (uint8_t i = 0; i < SLOTS; i++) {
        if (bdc_state[i].power == 0)
            continue;
        bdc_state[i].volts = bdc_volts(i);
        bdc_state[i].samples[bdc_state[i].count++] = bdc_state[i].volts;
        if (bdc_state[i].count >= SAMPLES) {
            float low = ADC_VOLTS;
            float high = 0;

            bdc_state[i].count = 0;
            for (int k = 0; k < SAMPLES; k++) {
                if (bdc_state[i].samples[k] < low)
                    low = bdc_state[i].samples[k];
                if (bdc_state[i].samples[k] > high)
                    high = bdc_state[i].samples[k];
            }
            if (high - low < 0.05f)
                bdc_state[i].steady = 1;
            else
                bdc_state[i].steady = 0;
        }
    }
}
