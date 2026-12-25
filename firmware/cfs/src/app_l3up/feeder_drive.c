/* cfs0 app: a slot's feeder motor on its AT8236 driver: the start-up of its pins and its current's ADC channel, the
 * run at a speed, and the 20 ms timer that watches the current and trims the hub by it (cfs_feed.decode.md, section
 * 1); the shell commands at8236_adc_test, at8236_adc_timer and at8236_pid_set. */
#include "app_l3up.h"

#define PIN_MODE_OUTPUT 0
#define PWM_PERIOD_NS 20000u
#define SPEED_MAX 255u
#define ADC_FULL_SCALE_V 3.3f
#define ADC_STEP (1.0f / 4096.0f)
#define FEEDER_TIMER_MS 20
#define FEEDER_WARM_UP (-5)
#define FEEDER_ROUNDS_READY 5
#define STEADY_SPREAD_V 0.05f
#define UPPER_OFFSET_V 0.2f
#define LOWER_OFFSET_V 0.1f
#define RT_OBJECT_CLASS_TIMER 10
#define RT_TIMER_PERIODIC_SOFT 6
#define ADC_PRINT_MS 200

enum { LIMIT_NONE, LIMIT_UPPER, LIMIT_LOWER };

float feeder_voltage(int16_t slot)
{
    rt_enter_critical();
    const struct feeder *f = &g_feeder[slot];
    rt_adc_enable(f->adc, f->adc_channel);
    int32_t raw = (int32_t)rt_adc_read(f->adc, f->adc_channel);
    rt_adc_disable(f->adc, f->adc_channel);
    rt_exit_critical();
    return (float)raw * ADC_FULL_SCALE_V * ADC_STEP;
}

static uint8_t voltages_steady(const struct feeder *f)
{
    float lowest = ADC_FULL_SCALE_V;
    float highest = 0.0f;

    for (uint8_t i = 0; i < FEEDER_VOLTS_KEPT; i++) {
        if (f->volts[i] < lowest)
            lowest = f->volts[i];
        if (f->volts[i] > highest)
            highest = f->volts[i];
    }
    return highest - lowest < STEADY_SPREAD_V;
}

static float voltages_mean(const struct feeder *f)
{
    float sum = 0.0f;

    for (uint32_t i = 0; i < FEEDER_VOLTS_KEPT; i++)
        sum += f->volts[i];
    return sum / FEEDER_VOLTS_KEPT;
}

static void limits_set(struct feeder *f, float volts)
{
    f->started = 1;
    f->start_volts = volts;
    f->upper = volts + UPPER_OFFSET_V;
    if (f->upper > ADC_FULL_SCALE_V)
        f->upper = ADC_FULL_SCALE_V;
    f->lower = volts - LOWER_OFFSET_V;
    if (f->lower < 0.0f)
        f->lower = 0.0f;
}

/* The hub's trim: below zero while the feeder pulls more than at its start, above zero while it pulls less. */
static float trim_step(struct feeder *f, float volts)
{
    if (volts >= f->upper)
        f->limit = LIMIT_UPPER;
    else if (volts <= f->lower)
        f->limit = LIMIT_LOWER;
    uint8_t loaded = f->limit == LIMIT_UPPER || (f->limit != LIMIT_LOWER && volts >= f->start_volts);
    if (f->loaded != loaded) {
        f->loaded = loaded;
        pid_reset(&f->pid);
    }
    float trim;
    if (loaded) {
        pid_gains_set(&f->pid, g_feeder_gains.bkp, g_feeder_gains.bki, g_feeder_gains.bkd);
        trim = -pid_step(&f->pid, f->upper, volts);
        return trim < 0.0f ? 0.0f : trim;
    }
    pid_gains_set(&f->pid, g_feeder_gains.outkp, g_feeder_gains.outki, g_feeder_gains.outkd);
    trim = -pid_step(&f->pid, f->lower, volts);
    return trim > 0.0f ? 0.0f : trim;
}

void feeder_timer(void *parameter)
{
    int8_t slot = (int8_t)(intptr_t)parameter;
    float reading = feeder_voltage(slot);
    struct feeder *f = &g_feeder[slot];

    f->volts[f->volts_next] = reading;
    if (++f->volts_next >= FEEDER_VOLTS_KEPT) {
        f->volts_next = 0;
        f->steady = voltages_steady(f);
    }
    f->rounds = (int8_t)(f->rounds + 1);
    if (f->rounds < FEEDER_ROUNDS_READY)
        return;
    f->rounds = FEEDER_ROUNDS_READY;
    float volts = voltages_mean(f);
    if (!f->started)
        limits_set(f, volts);
    float trim = trim_step(f, volts);
    if (f->trim)
        f->trim((int32_t)trim);
    g_motor_info.slot = slot;
    g_motor_info.feeder_voltage = volts;
    if (volts > g_motor_info.feeder_voltage_max)
        g_motor_info.feeder_voltage_max = volts;
    g_motor_info.feeder_thrust_voltage = f->lower;
    g_motor_info.feeder_resistance_voltage = f->upper;
    g_motor_info.feeder_target_speed = (uint8_t)f->speed;
    g_motor_info.feeder_pid_output = (int16_t)(int32_t)trim;
    if (prints_to_uart() && g_box.test_mode == MODE_BOX_AGING)
        printf("motor%d, average_vol=%d.%02d, starting_vol=%d.%02d\n", slot, (int)volts, hundredths(volts),
               (int)f->start_volts, hundredths(f->start_volts));
}

static int pwm_find(void **pwm, const char *name, uint8_t *missing)
{
    *pwm = rt_device_find(name);
    if (*pwm) {
        rt_kprintf("\033[32m[I/AT8236] ");
        rt_kprintf("find %s device!\n", name);
    } else {
        *missing = 1;
        rt_kprintf("\033[31m[E/AT8236] ");
        rt_kprintf("pwm run failed! can't find %s device!\n", name);
    }
    rt_kprintf("\033[0m\n");
    return *pwm != NULL;
}

void feeder_drive_init(int16_t slot)
{
    struct feeder *f = &g_feeder[slot];

    if (f->use_pwm) {
        if (!pwm_find(&f->out.pwm, f->pwm_name, &g_init_flags.feeder_pwm) ||
            !pwm_find(&f->pwm_2, f->pwm_2_name, &g_init_flags.feeder_pwm_2))
            return;
    } else {
        rt_pin_mode(f->out.pins[0], PIN_MODE_OUTPUT);
        rt_pin_mode(f->out.pins[1], PIN_MODE_OUTPUT);
    }
    f->adc = rt_device_find(f->adc_name);
    if (!f->adc) {
        g_init_flags.feeder_adc[slot] = 1;
        rt_kprintf("\033[31m[E/AT8236] ");
        rt_kprintf("adc run failed! can't find %s device!\n", f->adc_name);
        rt_kprintf("\033[0m\n");
        return;
    }
    f->trim = hub_trim_set;
    if (rt_object_get_type(&f->timer) == RT_OBJECT_CLASS_TIMER)
        rt_timer_detach(&f->timer);
    rt_timer_init(&f->timer, "acat", feeder_timer, (void *)(intptr_t)slot, rt_tick_from_millisecond(FEEDER_TIMER_MS),
                  RT_TIMER_PERIODIC_SOFT);
    pid_init(&f->pid);
    pid_limits_set(&f->pid, -255.0f, 255.0f);
}

static void channel_run(void *pwm, uint16_t channel, uint32_t pulse)
{
    rt_pwm_set(pwm, channel, PWM_PERIOD_NS, pulse);
    rt_pwm_enable(pwm, channel);
}

/* One input of the driver stays high and the other goes low, or low for the speed's share; both high brake. */
static void outputs_set(const struct feeder *f, uint16_t speed)
{
    uint32_t pulse = PWM_PERIOD_NS - speed * PWM_PERIOD_NS / SPEED_MAX;

    if (f->use_pwm) {
        channel_run(f->out.pwm, f->pwm_channel, f->dir ? pulse : PWM_PERIOD_NS);
        channel_run(f->pwm_2, f->pwm_2_channel, f->dir ? PWM_PERIOD_NS : pulse);
    } else {
        rt_pin_write(f->out.pins[0], !(f->dir && speed));
        rt_pin_write(f->out.pins[1], !(!f->dir && speed));
    }
}

void feeder_run(int16_t slot, uint16_t speed)
{
    struct feeder *f = &g_feeder[slot];

    outputs_set(f, speed);
    if (speed && f->speed != speed) {
        /* Stock's ! for ~ clears every feeder's bit, not this one's (notes/issues/cfs_firmware.md). */
        g_motor_info.blocked &= !(uint8_t)(1u << (slot + 1));
        g_motor_info.feeder_dir = (uint8_t)f->dir;
        f->volts_next = 0;
        f->rounds = FEEDER_WARM_UP;
        f->started = 0;
        f->limit = LIMIT_NONE;
        f->loaded = 0;
        rt_timer_start(&f->timer);
    } else {
        rt_timer_stop(&f->timer);
        if (f->trim)
            f->trim(0);
        pid_reset(&f->pid);
        g_motor_info.feeder_voltage = 0.0f;
        g_motor_info.feeder_voltage_max = 0.0f;
        g_motor_info.feeder_thrust_voltage = 0.0f;
        g_motor_info.feeder_resistance_voltage = 0.0f;
        g_motor_info.feeder_target_speed = 0;
        g_motor_info.feeder_pid_output = 0;
        f->steady = 0;
    }
    f->speed = speed;
}

void feeder_dir_set(int16_t slot, uint16_t dir)
{
    struct feeder *f = &g_feeder[slot];

    f->dir = dir;
    feeder_run(slot, (uint8_t)f->speed);
}

int at8236_adc_test(int argc, char **argv)
{
    int id = 0;

    if (argc >= 2)
        id = atoi(argv[1]);
    feeder_drive_init((int8_t)id);
    float volts = feeder_voltage((int8_t)id);
    rt_kprintf("at8236(%d) voltage=%d.%02d\n", id, (int)volts, hundredths(volts));
    return 0;
}

void feeder_voltage_timer(void *parameter)
{
    (void)parameter;
    float first = feeder_voltage(0);
    float second = feeder_voltage(1);

    rt_kprintf("voltage(%d)=%d.%02d, voltage(%d)=%d.%02d\n", 0, (int)first, hundredths(first), 1, (int)second,
               hundredths(second));
}

int at8236_adc_timer(void)
{
    rt_timer_init(&g_adc_print_timer, "adct", feeder_voltage_timer, NULL, rt_tick_from_millisecond(ADC_PRINT_MS),
                  RT_TIMER_PERIODIC_SOFT);
    rt_timer_start(&g_adc_print_timer);
    feeder_drive_init(0);
    feeder_drive_init(1);
    rt_kprintf("at8236 adc timer ok\n");
    return 0;
}

int at8236_pid_set(int argc, char **argv)
{
    struct feeder_gains *g = &g_feeder_gains;

    if (argc >= 7) {
        g->outkp = (float)atoi(argv[1]);
        g->outki = (float)atoi(argv[2]);
        g->outkd = (float)atoi(argv[3]);
        g->bkp = (float)atoi(argv[4]);
        g->bki = (float)atoi(argv[5]);
        g->bkd = (float)atoi(argv[6]);
    }
    rt_kprintf("at8236_pid_set outkp=%d outki=%d outkd=%d bkp=%d bki=%d bkd=%d\n", (int)g->outkp, (int)g->outki,
               (int)g->outkd, (int)g->bkp, (int)g->bki, (int)g->bkd);
    return 0;
}
