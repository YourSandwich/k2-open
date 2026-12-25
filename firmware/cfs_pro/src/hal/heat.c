/* CFS Pro main board: the drivers of the two drying chambers, 0x08013910-0x0801409f of cfs6_236: heater (PTC), its fan
 * with speed reading, the fan on the back, the heater's temperature sensor, and the console command `heat`. GPLv3. */
#include "hal.h"
#include "pins.h"

#define NTC_SAMPLES 5
#define NTC_BROKEN (-1280)
#define FAN_PERIOD 50000

struct chamber {
    char name[8];
    uint8_t ptc;
    uint8_t dry_fan;
    uint8_t fan_power;
    uint8_t fan_fg;
    uint8_t fan_timer;
    uint8_t fan_channel;
    uint8_t ntc;
    uint8_t ntc_adc;
    uint8_t fan_percent;
    uint8_t dry_on;
    uint8_t ptc_percent;
    uint8_t ptc_step;
    uint32_t fg_pulses;
    uint32_t fg_last;
    uint32_t fan_rpm;
};

struct ntc {
    uint16_t raw;
    uint16_t samples[NTC_SAMPLES];
    int16_t deg_mul10;
    uint8_t next;
};

/* The converter's reading at -15 to 150 degrees, one entry a degree. */
static const uint16_t ntc_table[] = {
    4068, 4067, 4065, 4063, 4061, 4060, 4058, 4056, 4053, 4051, 4049, 4046, 4044, 4041, 4038, 4035,
    4032, 4029, 4025, 4022, 4018, 4014, 4010, 4006, 4002, 3997, 3992, 3987, 3982, 3977, 3972, 3966,
    3960, 3954, 3947, 3941, 3934, 3927, 3919, 3912, 3904, 3896, 3887, 3879, 3870, 3860, 3851, 3841,
    3831, 3820, 3809, 3798, 3786, 3774, 3762, 3750, 3737, 3723, 3709, 3695, 3681, 3666, 3651, 3635,
    3619, 3603, 3586, 3569, 3551, 3533, 3515, 3496, 3477, 3458, 3438, 3417, 3396, 3375, 3354, 3332,
    3309, 3287, 3264, 3240, 3217, 3193, 3168, 3143, 3118, 3093, 3067, 3041, 3014, 2988, 2961, 2933,
    2906, 2878, 2850, 2822, 2793, 2765, 2736, 2707, 2678, 2649, 2619, 2590, 2560, 2530, 2501, 2471,
    2441, 2411, 2381, 2351, 2321, 2291, 2261, 2231, 2201, 2171, 2142, 2112, 2082, 2053, 2024, 1995,
    1966, 1937, 1908, 1880, 1852, 1823, 1795, 1768, 1741, 1713, 1686, 1660, 1633, 1607, 1581, 1555,
    1530, 1505, 1480, 1455, 1431, 1407, 1383, 1360, 1337, 1314, 1291, 1269, 1247, 1226, 1204, 1183,
    1163, 1142, 1122, 1102, 1083, 1064,
};

static struct chamber chambers[HEAT_CHAMBERS];
static struct rt_timer fan_fg_timer;
static struct ntc ntcs[HEAT_CHAMBERS];
static struct rt_timer ptc_timer;
static uint8_t timers_running;

static void fan_fg_pulse(void *arg)
{
    struct chamber *c = arg;

    c->fg_pulses++;
}

/* Every second: two pulses a turn. */
static void fan_fg_event(void *arg)
{
    for (uint8_t i = 0; i < HEAT_CHAMBERS; i++) {
        if (chambers[i].fan_percent) {
            chambers[i].fan_rpm = (chambers[i].fg_pulses - chambers[i].fg_last) * 30;
            chambers[i].fg_last = chambers[i].fg_pulses;
        } else {
            chambers[i].fan_rpm = 0;
        }
    }
}

static void ptc_set(uint8_t ch, uint8_t percent)
{
    if (percent > 100)
        percent = 100;
    if (percent) {
        if (chambers[ch].ptc_percent == 0) {
            chambers[ch].ptc_step = 0;
            rt_pin_write(chambers[ch].ptc, 1);
        }
    } else {
        rt_pin_write(chambers[ch].ptc, 0);
    }
    chambers[ch].ptc_percent = percent;
}

static int16_t ntc_degrees(uint16_t raw)
{
    uint8_t i;
    uint16_t step;
    uint16_t part = 0;

    if (raw >= ntc_table[0] || raw < ntc_table[165])
        return NTC_BROKEN;
    for (i = 0; i < 166; i++) {
        if (raw >= ntc_table[i])
            break;
    }
    step = ntc_table[i - 1] - ntc_table[i];
    if (step)
        part = (raw - ntc_table[i]) * 10 / step;
    return i * 10 + part - 150;
}

static uint16_t ntc_average(struct ntc *n, uint16_t raw)
{
    uint32_t sum = 0;

    n->raw = raw;
    n->samples[n->next % NTC_SAMPLES] = raw;
    n->next = (uint8_t)(n->next + 1) % NTC_SAMPLES;
    for (uint8_t i = 0; i < NTC_SAMPLES; i++)
        sum += n->samples[i];
    return sum / NTC_SAMPLES;
}

/* Every 100 ms: the heater is on for ptc_percent / 10 of ten steps, at least one; then its sensor is read. */
void ptc_out_event(void *arg)
{
    uint32_t raw;

    for (uint8_t i = 0; i < HEAT_CHAMBERS; i++) {
        struct chamber *c = &chambers[i];
        uint8_t on;

        c->ptc_step++;
        if (c->ptc_step >= 10) {
            c->ptc_step = 0;
            if (c->ptc_percent)
                rt_pin_write(c->ptc, 1);
            else
                rt_pin_write(c->ptc, 0);
        } else {
            on = c->ptc_percent / 10;
            if (c->ptc_percent && on == 0)
                on = 1;
            if (c->ptc_step >= on)
                rt_pin_write(c->ptc, 0);
        }
        rt_enter_critical();
        adc_start(0, c->ntc_adc);
        raw = adc_read(0, c->ntc_adc);
        adc_stop(0);
        rt_exit_critical();
        ntcs[i].deg_mul10 = ntc_degrees(ntc_average(&ntcs[i], raw));
    }
}

void fan_set(uint8_t ch, uint8_t percent)
{
    uint32_t pulse;
    uint8_t speed = percent;
    uint8_t on;

    if (speed >= 100)
        speed = 100;
    pulse = FAN_PERIOD - FAN_PERIOD / 100 * speed;
    on = percent != 0;
    if (percent) {
        rt_pin_write(chambers[ch].fan_power, on);
        chambers[ch].fan_percent = speed;
    } else {
        rt_pin_write(chambers[ch].fan_power, on);
        chambers[ch].fan_percent = percent;
    }
    pwm_set(chambers[ch].fan_timer, chambers[ch].fan_channel, FAN_PERIOD, pulse);
    pwm_enable(chambers[ch].fan_timer, chambers[ch].fan_channel, 0, on);
}

void heat_init(void)
{
    pwm_deinit(0);
    rt_pin_mode(5, PIN_INPUT);
    for (uint8_t i = 0; i < HEAT_CHAMBERS; i++) {
        struct chamber *c = &chambers[i];

        memcpy(c->name, heat_pins[i].name, sizeof(c->name));
        c->ptc = heat_pins[i].ptc;
        c->dry_fan = heat_pins[i].dry_fan;
        c->fan_power = heat_pins[i].fan_power;
        c->fan_fg = heat_pins[i].fan_fg;
        c->fan_timer = heat_pins[i].fan_timer;
        c->fan_channel = heat_pins[i].fan_channel;
        c->ntc = heat_pins[i].ntc;
        c->ntc_adc = heat_pins[i].ntc_adc;
        rt_pin_mode(c->ptc, PIN_OUTPUT);
        rt_pin_mode(c->dry_fan, PIN_OUTPUT);
        rt_pin_mode(c->fan_power, PIN_OUTPUT);
        rt_pin_mode(c->fan_fg, PIN_INPUT);
        pwm_init(c->fan_timer, c->fan_channel, FAN_PERIOD);
        pwm_enable(c->fan_timer, c->fan_channel, 0, 1);
        rt_pin_write(c->fan_power, 0);
        rt_pin_write(c->ptc, 0);
        rt_pin_write(c->dry_fan, 0);
        c->fan_percent = 0;
        c->fg_pulses = 0;
        c->fg_last = 0;
        c->ptc_percent = 0;
        pin_irq_attach(c->fan_fg, fan_fg_pulse, c);
        pin_irq_enable(c->fan_fg, PIN_FALLING);
        for (uint8_t k = 0; k < NTC_SAMPLES; k++)
            ntcs[i].samples[k] = 3904;
    }
    rt_pin_mode(18, PIN_OUTPUT);
    rt_pin_write(18, 0);
    if (!timers_running) {
        timers_running = 1;
        rt_timer_init(&ptc_timer, "ptc_out_event", ptc_out_event, RT_NULL, rt_tick_from_millisecond(100),
                      RT_TIMER_FLAG_PERIODIC | RT_TIMER_FLAG_SOFT_TIMER);
        rt_timer_start(&ptc_timer);
        rt_timer_init(&fan_fg_timer, "fan_fg_event", fan_fg_event, RT_NULL, rt_tick_from_millisecond(1000),
                      RT_TIMER_FLAG_PERIODIC | RT_TIMER_FLAG_SOFT_TIMER);
        rt_timer_start(&fan_fg_timer);
    }
}

void heat_fan_start(uint8_t ch, uint8_t power)
{
    if (ch < HEAT_CHAMBERS)
        fan_set(ch, power);
}

void heat_fan_stop(uint8_t ch)
{
    if (ch < HEAT_CHAMBERS)
        fan_set(ch, 0);
}

void heat_dry_start(uint8_t ch)
{
    if (ch < HEAT_CHAMBERS) {
        chambers[ch].dry_on = 1;
        rt_pin_write(chambers[ch].dry_fan, 1);
    }
}

void heat_dry_stop(uint8_t ch)
{
    if (ch < HEAT_CHAMBERS) {
        chambers[ch].dry_on = 0;
        rt_pin_write(chambers[ch].dry_fan, 0);
    }
}

void heat_ptc_start(uint8_t ch, uint8_t power)
{
    if (ch < HEAT_CHAMBERS)
        ptc_set(ch, power);
}

void heat_ptc_stop(uint8_t ch)
{
    if (ch < HEAT_CHAMBERS)
        ptc_set(ch, 0);
}

void heat_case_fan_off(void)
{
    rt_pin_write(18, 0);
}

void heat_case_fan_on(void)
{
    rt_pin_write(18, 1);
}

int16_t heat_ntc_get(uint8_t ch)
{
    if (ch < HEAT_CHAMBERS)
        return ntcs[ch].deg_mul10;
    return 0;
}

static inline __attribute__((always_inline)) uint32_t ac_read(void)
{
    uint32_t raw;

    rt_enter_critical();
    adc_start(0, 5);
    raw = adc_read(0, 5);
    adc_stop(0);
    rt_exit_critical();
    return raw;
}

bool heat_ac_connected(void)
{
    return ac_read() <= 3350;
}

uint16_t heat_fan_rpm(uint8_t ch)
{
    return chambers[ch].fan_rpm;
}

float heat_mcu_temperature(void)
{
    float deg;

    rt_enter_critical();
    deg = adc_mcu_temperature();
    rt_exit_critical();
    return deg;
}

static int heat(int argc, char **argv)
{
    uint8_t ch;
    uint8_t power;

    if (argc > 1) {
        if (strcmp(argv[1], "init") == 0) {
            heat_init();
            log_printf(0, "heat init\n");
        } else if (strcmp(argv[1], "ptc_start") == 0) {
            ch = atoi(argv[2]);
            power = atoi(argv[3]);
            if (ch < HEAT_CHAMBERS)
                ptc_set(ch, power);
        } else if (strcmp(argv[1], "ptc_stop") == 0) {
            heat_ptc_stop(atoi(argv[2]));
        } else if (strcmp(argv[1], "fan_start") == 0) {
            ch = atoi(argv[2]);
            power = atoi(argv[3]);
            if (ch < HEAT_CHAMBERS)
                fan_set(ch, power);
            rt_thread_mdelay(2200);
            log_printf(0, "fan[%d]=%drpm\n", ch, heat_fan_rpm(ch));
        } else if (strcmp(argv[1], "fan_stop") == 0) {
            heat_fan_stop(atoi(argv[2]));
        } else if (strcmp(argv[1], "get_ntc") == 0) {
            int16_t deg = heat_ntc_get(atoi(argv[2]));

            log_printf(0, "ntc deg_mul10=%d,deg=%d.%d", deg, deg / 10, (uint16_t)abs(deg % 10));
        } else if (strcmp(argv[1], "dry_start") == 0) {
            heat_dry_start(atoi(argv[2]));
        } else if (strcmp(argv[1], "dry_stop") == 0) {
            heat_dry_stop(atoi(argv[2]));
        } else if (strcmp(argv[1], "fan_get") == 0) {
            ch = atoi(argv[2]);
            if (ch < HEAT_CHAMBERS)
                log_printf(0, "fan[%d]=%drpm\n", ch, heat_fan_rpm(ch));
        } else if (strcmp(argv[1], "ac_get") == 0) {
            float volt = ac_read() * 3.3f / 4096;

            log_printf(0, "ac volt = %d.%02dV \n", (uint32_t)volt, (uint32_t)(volt * 100) % 100);
        } else if (strcmp(argv[1], "mcu_get") == 0) {
            for (uint8_t i = 0; i < 5; i++) {
                float deg = heat_mcu_temperature();

                log_printf(0, "mcu temp = %d.%02dC \n", (uint32_t)deg, (uint32_t)(deg * 100) % 100);
                rt_thread_mdelay(100);
            }
        } else if (strcmp(argv[1], "adc_get") == 0) {
            rt_tick_t start = rt_tick_get();

            rt_enter_critical();
            adc_read(0, 2);
            rt_exit_critical();
            log_printf(0, "adc dly=%d\n", rt_tick_get() - start);
        }
    } else {
        log_printf(0, "Usage: \n");
        log_printf(0, "heat <init>  --init\n");
        log_printf(0, "heat <ptc_start> <ch> <power> \n");
        log_printf(0, "heat <ptc_stop> <ch>\n");
        log_printf(0, "heat <fan_start> <ch> <power> \n");
        log_printf(0, "heat <fan_stop> <ch>\n");
        log_printf(0, "heat <dry_start> <ch>\n");
        log_printf(0, "heat <dry_stop> <ch>\n");
        log_printf(0, "heat <fan_get> <ch>\n");
        log_printf(0, "heat <ac_get> \n");
        log_printf(0, "heat <mcu_get> \n");
    }
    return 0;
}
CONSOLE_COMMAND(heat, "heat [init/ptc_start/ptc_stop]");

void heat_ptc_timer_start(void)
{
    rt_timer_start(&ptc_timer);
}

void heat_ptc_timer_stop(void)
{
    rt_timer_stop(&ptc_timer);
}
