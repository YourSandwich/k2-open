/* cfs0 app: the measuring wheel as an odometer (odometer_magnetic by its log tag): its encoder's bus and pins, the
 * 20 ms timer that keeps the position, and the shell command odo_mag. */
#include "app_l3up.h"
#include "clib.h"

#define WHEEL_SELECT_PIN 28
#define PIN_MODE_OUTPUT 0
#define PIN_MODE_INPUT_PULLDOWN 3
#define SPI_MODE 3
#define ENCODER_REG_ID 1
#define ENCODER_ID 0x7e
#define WHEEL_TIMER_MS 20
#define MONITOR_POLLS 10
#define RT_TIMER_PERIODIC_SOFT 6

void wheel_line_direction(uint8_t line, uint8_t output)
{
    rt_pin_mode(g_wheel.pins[line], output == 1 ? PIN_MODE_OUTPUT : PIN_MODE_INPUT_PULLDOWN);
}

void wheel_line_write(uint8_t line, uint8_t level)
{
    rt_pin_write(g_wheel.pins[line], level);
}

uint8_t wheel_line_read(uint8_t line)
{
    return (uint8_t)rt_pin_read(g_wheel.pins[line]);
}

void wheel_bus_init(void)
{
    soft_spi_init(&g_wheel_spi, &g_wheel_spi_pins, SPI_MODE);
    rt_pin_mode(WHEEL_SELECT_PIN, PIN_MODE_OUTPUT);
    rt_pin_write(WHEEL_SELECT_PIN, 1);
}

int wheel_bus_transfer(const uint8_t *out, uint8_t *in, uint32_t len, uint32_t timeout_ms)
{
    (void)timeout_ms;
    rt_pin_write(WHEEL_SELECT_PIN, 0);
    soft_spi_transfer(&g_wheel_spi, out, in, len);
    rt_pin_write(WHEEL_SELECT_PIN, 1);
    return 0;
}

int wheel_step_read(void)
{
    rt_enter_critical();
    int32_t step = encoder_step(&g_encoder);
    g_wheel.value = (float)step;
    rt_exit_critical();
    return step;
}

static void position_print(float mm)
{
    rt_kprintf("odometer_magnetic current position:%d.%02dmm\n", (int)mm, hundredths_abs(mm));
}

void wheel_timer(void *parameter)
{
    (void)parameter;
    wheel_step_read();
    if (g_wheel.monitor == 0 || ++g_wheel.polls != MONITOR_POLLS)
        return;
    g_wheel.polls = 0;
    if (g_wheel.value == g_wheel.shown)
        return;
    g_wheel.shown = g_wheel.value;
    position_print(wheel_mm());
}

/* Writes the id when the encoder does not have it; 1 when it reads back. */
int wheel_id_check(void)
{
    uint8_t want = ENCODER_ID;
    uint8_t got = 0;

    encoder_reg_read(&g_encoder, ENCODER_REG_ID, &got, 1);
    if (want != got) {
        encoder_reg_write(&g_encoder, ENCODER_REG_ID, &want, 1);
        encoder_reg_read(&g_encoder, ENCODER_REG_ID, &got, 1);
    }
    rt_kprintf("\033[0m[D/odometer_magnetic] ");
    rt_kprintf("read userid %s, id=0x%02x", want == got ? "success" : "fail", got);
    rt_kprintf("\033[0m\n");
    return want == got;
}

static void init_error_print(const char *what)
{
    g_init_flags.wheel = 1;
    rt_kprintf("\033[31m[E/odometer_magnetic] ");
    rt_kprintf(what);
    rt_kprintf("\033[0m\n");
}

void wheel_init(void)
{
    if (g_wheel.started == 1)
        return;
    g_wheel.started = 1;
    encoder_setup(&g_encoder, &g_wheel_bus, g_wheel.reply);
    encoder_zero(&g_encoder);
    void *timer = rt_timer_create("mtt", wheel_timer, NULL, rt_tick_from_millisecond(WHEEL_TIMER_MS), RT_TIMER_PERIODIC_SOFT);
    if (!timer) {
        init_error_print("odometer_magnetic_init mt6826_timer create fail");
        return;
    }
    rt_timer_start(timer);
    if (!wheel_id_check())
        init_error_print("odometer_magnetic_init communication fail");
}

void wheel_zero(void)
{
    encoder_zero(&g_encoder);
    g_wheel.value = 0.0f;
}

int odo_mag(int argc, char **argv)
{
    if (argc > 1) {
        if (strcmp(argv[1], "init") == 0) {
            g_wheel.shell_ready = 1;
            wheel_init();
            return 0;
        }
        if (g_wheel.shell_ready == 0) {
            rt_kprintf("Please using 'odo_mag init' first.\n");
            return 0;
        }
        if (strcmp(argv[1], "reset") == 0) {
            wheel_zero();
            return 0;
        }
        if (strcmp(argv[1], "test") == 0) {
            rt_kprintf("odo_mag communication %s\n", wheel_id_check() ? "success" : "fail");
            return 0;
        }
        if (strcmp(argv[1], "monitor") == 0) {
            g_wheel.monitor = (uint8_t)(unsigned int)atof(argv[2]);
            return 0;
        }
        if (strcmp(argv[1], "read") != 0)
            return 0;
        if (argc >= 3) {
            if (strcmp(argv[2], "step") == 0) {
                rt_kprintf("odometer_magnetic current step:%d\n", wheel_step_read());
                return 0;
            }
            if (strcmp(argv[2], "mm") == 0) {
                position_print(wheel_mm());
                return 0;
            }
        }
    }
    rt_kprintf("Usage: \n");
    rt_kprintf("odo_mag init            - init magnetic odometer\n");
    rt_kprintf("odo_mag test            - test magnetic odometer communication\n");
    rt_kprintf("odo_mag monitor [en]    - print magnetic odometer positon\n");
    rt_kprintf("odo_mag reset           - reset magnetic odometer\n");
    rt_kprintf("odo_mag read step       - read raw value of magnetic odometer\n");
    rt_kprintf("odo_mag read mm         - read position of magnetic odometer\n");
    return 0;
}
