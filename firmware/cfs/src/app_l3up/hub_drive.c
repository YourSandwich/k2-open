/* cfs0 app: the hub's brushless motor on its MS3791 driver: start-up, the run at a speed either way, the 40 ms timer
 * that holds the speed by the motor's FG pulses and watches the load, the trim a feeder asks for (cfs_feed.decode.md,
 * "Hub BLDC"); the shell commands MS3791_test, MS3791_read_fg and ms3791_pid_set. */
#include "app_l3up.h"
#include "cfs0.h"
#include "clib.h"

#define RCU_GPIOE RCU_REGIDX_BIT(0x18U, 6U)
#define HUB_DIR_PIN 67
#define HUB_BRAKE_PIN 68
#define HUB_FG_PIN 75
#define PIN_MODE_OUTPUT 0
#define PIN_MODE_INPUT_PULLUP 2
#define PIN_MODE_OUTPUT_OD 4
#define PIN_IRQ_FALLING 1
#define PIN_IRQ_ENABLE 1
#define HUB_PWM_CHANNEL 2
#define HUB_PWM_PERIOD_NS 50000
#define HUB_SPEED_MAX 255
#define HUB_RPS_MAX 50
#define HUB_PULSES_A_TURN 6.0f
#define HUB_TIMER_MS 40
#define HUB_STOPPED_RPS 1e-6f
#define HUB_STALL_ROUNDS 20
#define HUB_SLOW_GRACE 2
#define HUB_OVERLOAD_PERCENT 70
#define HUB_OUTPUT_MIN 80.0f
#define RT_TIMER_PERIODIC_SOFT 6

void hub_dir_set(uint8_t on)
{
    rt_pin_write(HUB_DIR_PIN, on == 0);
    g_hub.dir = on;
}

/* The motor's input is inverted: a full pulse stops it. */
static void hub_pwm_set(int32_t speed)
{
    rt_pwm_set(g_hub.pwm, HUB_PWM_CHANNEL, HUB_PWM_PERIOD_NS,
               (uint32_t)((HUB_SPEED_MAX - speed) * HUB_PWM_PERIOD_NS / HUB_SPEED_MAX));
    rt_pwm_enable(g_hub.pwm, HUB_PWM_CHANNEL);
}

/* The speed's PID; returns its output. A motor that stands still for 20 rounds counts as stalled. */
static float hub_speed_hold(void)
{
    if (__builtin_fabsf(g_hub.rps) < HUB_STOPPED_RPS) {
        g_hub.slow_grace = HUB_SLOW_GRACE;
        if (g_hub.stall_count)
            g_hub.stall_count--;
    } else if (g_hub.slow_grace) {
        g_hub.slow_grace--;
    } else {
        g_hub.stall_count = HUB_STALL_ROUNDS;
    }
    float target = (float)((g_hub.trim + g_hub.speed) * HUB_RPS_MAX / HUB_SPEED_MAX);
    float output = pid_step(&g_hub.pid, target, g_hub.rps);
    hub_pwm_set((uint16_t)(uint32_t)output);
    g_motor_info.hub_target_speed = target;
    g_motor_info.hub_curr_speed = g_hub.rps;
    g_motor_info.hub_pid_output = (uint8_t)(uint32_t)output;
    return output;
}

/* Overloaded: more than 70 % of the last 56 outputs stood at the limit. */
static void hub_load_step(uint8_t output)
{
    uint8_t oldest;

    if (rt_ringbuffer_data_len(&g_hub.outputs) == HUB_OUTPUTS_KEPT) {
        if (g_hub.full_outputs * 100 / HUB_OUTPUTS_KEPT > HUB_OVERLOAD_PERCENT) {
            g_hub.overloaded = 1;
            g_hub.load_watch = 0;
        }
        rt_ringbuffer_getchar(&g_hub.outputs, &oldest);
        if (oldest == HUB_SPEED_MAX)
            g_hub.full_outputs--;
    }
    rt_ringbuffer_putchar(&g_hub.outputs, output);
    if (output == HUB_SPEED_MAX)
        g_hub.full_outputs++;
}

void hub_speed_timer(void *parameter)
{
    (void)parameter;
    uint32_t pulses = g_hub.fg_count;
    float output = 0.0f;

    g_hub.rps = (float)(pulses - g_hub.fg_last) * 1000.0f / HUB_TIMER_MS / HUB_PULSES_A_TURN;
    if (g_hub.speed)
        output = hub_speed_hold();
    g_hub.fg_last = pulses;
    if (g_hub.load_watch && ++g_hub.load_rounds == 1) {
        g_hub.load_rounds = 0;
        hub_load_step((uint8_t)(uint32_t)output);
    }
}

void hub_drive_init(void)
{
    g_hub.pwm = NULL;
    rcu_periph_clock_enable(RCU_GPIOE);
    rt_pin_mode(HUB_DIR_PIN, PIN_MODE_OUTPUT);
    rt_pin_write(HUB_DIR_PIN, 0);
    rt_pin_mode(HUB_BRAKE_PIN, PIN_MODE_OUTPUT_OD);
    rt_pin_write(HUB_BRAKE_PIN, 1);
    rt_pin_mode(HUB_FG_PIN, PIN_MODE_INPUT_PULLUP);
    rt_pin_attach_irq(HUB_FG_PIN, PIN_IRQ_FALLING, hub_fg_isr, NULL);
    rt_pin_irq_enable(HUB_FG_PIN, PIN_IRQ_ENABLE);
    pid_init(&g_hub.pid);
    pid_limits_set(&g_hub.pid, HUB_OUTPUT_MIN, HUB_SPEED_MAX);
    pid_gains_set(&g_hub.pid, g_hub_gains.kp, g_hub_gains.ki, g_hub_gains.kd);
    rt_ringbuffer_init(&g_hub.outputs, g_hub.outputs_pool, sizeof g_hub.outputs_pool);
    rt_timer_init(&g_hub.timer, "tim_rotational_speed_detect", hub_speed_timer, NULL,
                  rt_tick_from_millisecond(HUB_TIMER_MS), RT_TIMER_PERIODIC_SOFT);
    g_hub.pwm = rt_device_find("pwm1");
    if (g_hub.pwm) {
        rt_kprintf("\033[32m[I/MS3791] ");
        rt_kprintf("find MS3791 enable device!\n");
    } else {
        g_init_flags.hub_pwm = 1;
        rt_kprintf("\033[31m[E/MS3791] ");
        rt_kprintf("pwm run failed! can't find MS3791 enable dev!\n");
    }
    rt_kprintf("\033[0m\n");
}

void hub_run(uint32_t speed)
{
    if (speed > HUB_SPEED_MAX)
        speed = HUB_SPEED_MAX;
    g_hub.speed_before = g_hub.speed;
    if (speed) {
        g_hub.fg_count = 0;
        g_hub.fg_last = 0;
        hub_pwm_set((int32_t)speed + g_hub.trim);
    } else {
        hub_pwm_set(0);
    }
    g_hub.speed = (uint16_t)speed;
    if (speed) {
        g_motor_info.blocked = 0;
        g_motor_info.hub_dir = g_hub.dir;
        rt_timer_start(&g_hub.timer);
    } else {
        rt_timer_stop(&g_hub.timer);
        pid_reset(&g_hub.pid);
        g_hub.stall_count = HUB_STALL_ROUNDS;
        g_motor_info.hub_target_speed = 0.0f;
        g_motor_info.hub_curr_speed = 0.0f;
        g_motor_info.hub_pid_output = 0;
    }
}

void hub_forward(uint16_t speed)
{
    rt_pin_write(HUB_BRAKE_PIN, 0);
    hub_dir_set(0);
    hub_run(speed);
}

void hub_reverse(uint16_t speed)
{
    rt_pin_write(HUB_BRAKE_PIN, 0);
    hub_dir_set(1);
    hub_run(speed);
}

void hub_stop(void)
{
    rt_pin_write(HUB_BRAKE_PIN, 1);
    hub_run(0);
}

void hub_load_reset(void)
{
    g_hub.overloaded = 0;
    g_hub.full_outputs = 0;
    rt_ringbuffer_reset(&g_hub.outputs);
}

/* A feeder's PID output moves the hub's speed by its share of what is left up to full speed, or down to none. */
void hub_trim_set(int32_t output)
{
    uint8_t range = output > 0 ? (uint8_t)(HUB_SPEED_MAX - g_hub.speed) : (uint8_t)g_hub.speed;

    if ((double)output > -1e-6 && (float)output < 1e-6f)
        g_hub.trim = 0;
    else
        g_hub.trim = (int16_t)((int32_t)((uint32_t)output * range) / HUB_SPEED_MAX);
}

int hub_init(void)
{
    hub_drive_init();
    hub_run(0);
    rt_pin_write(HUB_BRAKE_PIN, 1);
    return 0;
}

int ms3791_test(int argc, char **argv)
{
    int speed = 128;
    int dir = 0;

    if (argc >= 3) {
        speed = atoi(argv[2]);
        dir = atoi(argv[1]);
    }
    rt_kprintf("MS3791_test speed=%d dir=%d\n", speed, dir);
    rt_pin_write(HUB_BRAKE_PIN, 0);
    hub_dir_set((uint8_t)dir);
    hub_run((uint16_t)speed);
    return 0;
}

int ms3791_read_fg(void)
{
    rt_kprintf("MS3791_read_fg pluse=%d\n", g_hub.fg_count);
    return 0;
}

int ms3791_pid_set(int argc, char **argv)
{
    struct pid_gains *g = &g_hub_gains;

    if (argc >= 4) {
        g->kp = (float)atof(argv[1]);
        g->ki = (float)atof(argv[2]);
        g->kd = (float)atof(argv[3]);
    }
    pid_gains_set(&g_hub.pid, g->kp, g->ki, g->kd);
    rt_kprintf("ms3791_pid_set kp=%d.%02d ki=%d.%02d kd=%d.%02d\n", (int)g->kp, hundredths(g->kp), (int)g->ki,
               hundredths(g->ki), (int)g->kd, hundredths(g->kd));
    return 0;
}
