/* cfs0 app: pins and motors under test: the io_pin_test shell command (each slot's LED lines against the limit inputs
 * they drive, then the buffer limit pins against each other), the GPIO test of fourteen pin pairs, and each feeder's
 * sense voltage with its output off, then on, for the main board's test and for the mother board's. */
#include "app_l3up.h"

#define IO_TEST_LINES 8
#define IO_TEST_SETTLE_US 200
#define IO_TEST_BLUE_LIMIT_BASE 11
#define PIN_MODE_OUTPUT 0
#define PIN_MODE_INPUT 1
#define PIN_MODE_INPUT_PULLUP 2
#define GPIO_SETTLE_MS 10
#define GPIO_FAIL_SET 1
#define GPIO_FAIL_CLEAR 2
#define BDC_ROUNDS 2
#define BDC_SETTLE_MS 500
#define BDC_MILLI 1000
#define BDC_MIN_V 0.009f
#define BDC_PINS 3
#define SLOT_OUTPUT_SAVE 0xff

/* Each report line goes to the RT-Thread console and then to printf's. */
static void io_report(const char *fmt, int n)
{
    rt_kprintf(fmt, n);
    printf(fmt, n);
}

void io_pin_test(void)
{
    for (uint8_t i = 0; i < IO_TEST_LINES; i++) {
        uint8_t red = i < CFS_SLOTS;
        uint8_t slot = red ? i : (uint8_t)(i - CFS_SLOTS);

        slot_led_line(slot, red, 1);
        rt_hw_us_delay(IO_TEST_SETTLE_US);
        if (red) {
            if (input_read(i) == 0)
                continue;
            io_report("========ERROR========\n", 0);
            io_report("RED%d_CTL\n", i + 1);
        } else {
            if (input_read((uint8_t)(IO_TEST_BLUE_LIMIT_BASE - i)) == 0)
                continue;
            io_report("========ERROR========\n", 0);
            io_report("BLUE%d_CTL\n", slot + 1);
        }
        io_report("LIMIT_%d\n", i + 1);
    }
    rt_pin_mode(BUF_LIMIT_1_PIN, PIN_MODE_OUTPUT);
    uint8_t level = (uint8_t)rt_pin_read(BUF_LIMIT_1_PIN);
    if (level == (uint8_t)rt_pin_read(BUF_LIMIT_2_PIN)) {
        rt_pin_write(BUF_LIMIT_1_PIN, level == 0);
        rt_hw_us_delay(IO_TEST_SETTLE_US);
        if (rt_pin_read(BUF_LIMIT_2_PIN) != level) {
            led_lines_off();
            return;
        }
    }
    io_report("========ERROR========\n", 0);
    io_report("BUF_LIMIT_1: PD8\n", 0);
    io_report("BUF_LIMIT_2: PD9\n", 0);
    led_lines_off();
}

void gpio_result_print(uint8_t err)
{
    if (err != 0)
        rt_kprintf("NG !!!, ret %d\n", err);
    else
        rt_kprintf("OK\n");
}

uint8_t gpio_pair_check(uint8_t in, uint8_t out)
{
    rt_pin_mode(in, PIN_MODE_INPUT);
    rt_pin_mode(out, PIN_MODE_OUTPUT);
    rt_pin_write(out, 1);
    rt_thread_mdelay(GPIO_SETTLE_MS);
    if (rt_pin_read(in) != 1)
        return GPIO_FAIL_SET;
    rt_pin_write(out, 0);
    rt_thread_mdelay(GPIO_SETTLE_MS);
    if (rt_pin_read(in) != 0)
        return GPIO_FAIL_CLEAR;
    return 0;
}

uint8_t gpio_pair_check_both(uint8_t a, uint8_t b)
{
    uint8_t err = gpio_pair_check(a, b);

    if (err == 0) {
        err = gpio_pair_check(b, a);
        if (err != 0)
            err++;
    }
    return err;
}

uint8_t gpio_pair_check_pullup(uint8_t in, uint8_t out)
{
    rt_pin_mode(in, PIN_MODE_INPUT_PULLUP);
    rt_pin_mode(out, PIN_MODE_OUTPUT);
    rt_pin_write(out, 1);
    rt_thread_mdelay(GPIO_SETTLE_MS);
    if (rt_pin_read(in) != 0)
        return GPIO_FAIL_SET;
    rt_pin_write(out, 0);
    rt_thread_mdelay(GPIO_SETTLE_MS);
    if (rt_pin_read(in) != 1)
        return GPIO_FAIL_CLEAR;
    return 0;
}

static uint8_t gpio_pair_run(const char *name, uint8_t a, uint8_t b, int both, uint8_t *ok)
{
    rt_kprintf(name);
    rt_kprintf("pin%d, pin%d: ", a, b);
    uint8_t err = both ? gpio_pair_check_both(a, b) : gpio_pair_check_pullup(a, b);
    gpio_result_print(err);
    *ok = err == 0;
    return err;
}

void gpio_test(void)
{
    uint8_t *ok = &g_board_test.gpio[0];

    rt_kprintf("========== GPIO TEST ==========\n");
    uint8_t err = gpio_pair_run("PIN_LIMIT_1(in)/PIN_RED1_CTL(out): TP42/TP28: ", 55, 38, 0, &ok[0]);
    err += gpio_pair_run("PIN_LIMIT_2(in)/PIN_RED2_CTL(out): TP44/TP27: ", 54, 39, 0, &ok[1]);
    err += gpio_pair_run("PIN_LIMIT_3(in)/PIN_RED3_CTL(out): TP46/TP26: ", 53, 40, 0, &ok[2]);
    err += gpio_pair_run("PIN_LIMIT_4(in)/PIN_RED4_CTL(out): TP48/TP25: ", 52, 41, 0, &ok[3]);
    err += gpio_pair_run("PIN_LIMIT_5(in)/PIN_BLUE1_CTL(out): TP43/TP40: ", 71, 23, 0, &ok[4]);
    err += gpio_pair_run("PIN_LIMIT_6(in)/PIN_BLUE2_CTL(out): TP45/TP39: ", 72, 20, 0, &ok[5]);
    err += gpio_pair_run("PIN_LIMIT_7(in)/PIN_BLUE3_CTL(out): TP47/TP86: ", 73, 21, 0, &ok[6]);
    err += gpio_pair_run("PIN_LIMIT_8(in)/PIN_BLUE4_CTL(out): TP49/TP85: ", 74, 22, 0, &ok[7]);
    err += gpio_pair_run("BUF_LIMIT_1(in&out)/BUF_LIMIT_2(in&out): TP87/TP88: ", BUF_LIMIT_1_PIN, BUF_LIMIT_2_PIN, 1,
                         &ok[8]);
    err += gpio_pair_run("PIN_CS(in&out)/PIN_RD(in&out): TP82/TP83: ", 33, 34, 1, &ok[9]);
    err += gpio_pair_run("PIN_WR(in&out)/PIN_DAT(in&out): TP80/TP81: ", 35, 36, 1, &ok[10]);
    err += gpio_pair_run("PIN_ADDRESS_A(in)/PIN_BG_CTL(out): TP62/TP84: ", 11, 16, 0, &ok[11]);
    err += gpio_pair_run("PIN_ADDRESS_B(in&out)/PIN_IO_POWER(in&out): TP63/TP64: ", 12, 6, 1, &ok[12]);
    /* stock's flag slot for this pair is the WR/DAT pair's (notes/issues/cfs_firmware.md, GPIO test) */
    err += gpio_pair_run("PIN_HUM(in&out)/PIN_TEM(in&out): TP65/TP66: ", 7, 4, 1, &ok[10]);
    rt_kprintf("========== GPIO TEST: %s ==========\n\n", err == 0 ? "OK" : "NG!!!");
}

/* A slot's sense input and its driver's two outputs, to look at when the voltage is missing. */
static const char *const bdc_pins[CFS_SLOTS][BDC_PINS] = {
    {"IDETA_ADC_MCU:PC5\n", "YA_PWM_1:PD2\n", "YA_PWM_2:PD3\n"},
    {"IDETB_ADC_MCU:PC1\n", "YB_PWM_1:PD0\n", "YB_PWM_2:PD1\n"},
    {"IDETC_ADC_MCU:PA1\n", "YC_PWM_1:PD14\n", "YC_PWM_2:PD15\n"},
    {"IDETD_ADC_MCU:PA0\n", "YD_PWM_1:PD12\n", "YD_PWM_2:PD13\n"}};

/* Stock negates with negs, so INT_MIN stays INT_MIN; the unsigned negation keeps that without overflow. */
static int milli_part(float volts)
{
    int milli = (int)(volts * (float)BDC_MILLI);

    if (milli < 0)
        milli = (int)(0u - (uint32_t)milli);
    return milli % BDC_MILLI;
}

static int feeder_senses(uint8_t slot, float volts)
{
    return g_init_flags.feeder_adc[slot] == 0 && float_bits(volts) >= float_bits(BDC_MIN_V);
}

void bdc_detect(void)
{
    uint8_t reported[CFS_SLOTS] = {0};

    for (uint8_t round = 0; round < BDC_ROUNDS; round++) {
        for (uint8_t slot = 0; slot < CFS_SLOTS; slot++)
            slot_output_set(slot, round != 0, SLOT_OUTPUT_SAVE);
        rt_kprintf("=======bdc detect========\n");
        rt_thread_mdelay(BDC_SETTLE_MS);
        for (uint8_t slot = 0; slot < CFS_SLOTS; slot++) {
            float volts = feeder_voltage((int8_t)slot);
            rt_kprintf("%d vol:%d.%03dV  ", slot, (int)volts, milli_part(volts));
            if (feeder_senses(slot, volts) || reported[slot])
                continue;
            reported[slot] = 1;
            g_board_test.bdc[slot] = 0;
            rt_kprintf("========ERROR========\n");
            for (uint8_t i = 0; i < BDC_PINS; i++)
                rt_kprintf(bdc_pins[slot][i]);
        }
        rt_kprintf("\n");
    }
    rt_kprintf("bdc stop \n");
    for (uint8_t slot = 0; slot < CFS_SLOTS; slot++)
        feeder_run((int8_t)slot, 0);
}

void feeders_voltage_test(void)
{
    uint8_t reported[CFS_SLOTS] = {0};

    for (uint8_t round = 0; round < BDC_ROUNDS; round++) {
        for (uint8_t slot = 0; slot < CFS_SLOTS; slot++)
            slot_output_set(slot, round != 0, SLOT_OUTPUT_SAVE);
        rt_thread_mdelay(BDC_SETTLE_MS);
        for (uint8_t slot = 0; slot < CFS_SLOTS; slot++) {
            float volts = feeder_voltage((int8_t)slot);
            PRINT_BOTH("%d vol:%d.%03dV  ", slot, (int)volts, milli_part(volts));
            if (feeder_senses(slot, volts) || reported[slot])
                continue;
            reported[slot] = 1;
            PRINT_BOTH("========ERROR========\n");
            for (uint8_t i = 0; i < BDC_PINS; i++)
                PRINT_BOTH(bdc_pins[slot][i]);
        }
        PRINT_BOTH("\n");
    }
    feeders_stop();
}
