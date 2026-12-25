/* cfs0 app: the AHT10 humidity sensor on "i2c0": its set-up and reading, the shell commands that print a reading
 * (aht10_sample) and fix one (temp_humi), and the sensor test against the peer's reading that the 0x52 request brings. */
#include "app_l3up.h"

#define AHT10_BUS "i2c0"
#define AHT10_ADDRESS 0x38
#define AHT10_MEASURE_MS 200
#define AHT10_TRIES 3
#define AHT10_FULL_SCALE (1 << 20)
#define I2C_WRITE 0
#define I2C_READ 1
#define AHT10_NAME_LEN 8
#define SENSOR_GLYPH_POS 4
#define SENSOR_SETTLE_MS 2500
#define SENSOR_REPLY_POLL_MS 100
#define SENSOR_TRIES 3
#define SENSOR_TEMP_SLACK 2
#define SENSOR_HUM_SLACK 5
#define SENSOR_FAIL_LETTER 'E'

/* A measurement, 20 bits each of humidity and temperature after a status byte; 1 when a transfer fails, else 0. */
int aht10_read(float *temp, float *hum)
{
    uint8_t measure[3] = {0xac, 0x33, 0x00};
    uint8_t answer[6];
    struct i2c_msg msg = {AHT10_ADDRESS, I2C_WRITE, sizeof measure, measure};

    if (rt_i2c_transfer(g_aht10.bus, &msg, 1) != 1)
        return 1;
    rt_thread_mdelay(AHT10_MEASURE_MS);
    msg.addr = AHT10_ADDRESS;
    msg.flags = I2C_READ;
    msg.len = sizeof answer;
    msg.buf = answer;
    if (rt_i2c_transfer(g_aht10.bus, &msg, 1) != 1)
        return 1;
    if (g_aht10.fixed) {
        *hum = (float)g_aht10.hum_set;
        *temp = (float)g_aht10.temp_set;
        return 0;
    }
    uint32_t raw_hum = (uint32_t)answer[1] << 12 | (uint32_t)answer[2] << 4 | answer[3] >> 4;
    uint32_t raw_temp = (answer[3] & 0xfu) << 16 | (uint32_t)answer[4] << 8 | answer[5];
    *hum = (float)(raw_hum * 100.0 / AHT10_FULL_SCALE);
    *temp = (float)(raw_temp * 200.0 / AHT10_FULL_SCALE - 50.0);
    return 0;
}

/* 0 ready, 1 no such bus, 2 no reading in three tries. */
int aht10_init(void)
{
    float temp, hum;
    uint8_t tries = 0;
    int failed;

    g_aht10.bus = rt_device_find(AHT10_BUS);
    if (!g_aht10.bus) {
        rt_kprintf("can't find %s device!\n", AHT10_BUS);
        return 1;
    }
    do {
        failed = aht10_read(&temp, &hum);
    } while (failed && ++tries < AHT10_TRIES);
    if (failed == 1)
        return 2;
    g_aht10.ready = 1;
    return 0;
}

void temp_humi(int argc, char **argv)
{
    (void)argc;
    g_aht10.fixed = 1;
    g_aht10.temp_set = atoi(argv[1]);
    g_aht10.hum_set = atoi(argv[2]);
    rt_kprintf("dbg_temp = %d, dbg_humi = %d\n", g_aht10.temp_set, g_aht10.hum_set);
}

void aht10_sample(int argc, char **argv)
{
    float hum = 0.0f, temp = 0.0f;
    char name[AHT10_NAME_LEN];

    rt_strncpy(name, argc == 2 ? argv[1] : "i2c0", sizeof name);
    if (g_aht10.ready == 0) {
        aht10_init();
        if (g_aht10.ready == 0) {
            rt_kprintf("initialize sensor failed!\n");
            return;
        }
    }
    aht10_read(&temp, &hum);
    rt_kprintf("read aht10 sensor humidity   : %d.%d %%\n", (int)hum, (int)(hum * 10.0f) % 10);
    float tenths = temp >= 0.0f ? temp * 10.0f : temp * -10.0f;
    rt_kprintf("read aht10 sensor temperature: %d.%d\302\260C\n", (int)temp, (int)tenths % 10);
}

void sensor_test(void)
{
    float temp = 0.0f, hum = 0.0f;
    int8_t own_temp = 0;
    uint8_t own_hum = 0;

    lcd_glyph_put(SENSOR_GLYPH_POS, 0, 1);
    if (g_init_flags.aht10 != 0) {
        rt_kprintf("sensor_init_fail!\n");
        lcd_glyph_put(SENSOR_GLYPH_POS, lcd_letter_glyph(SENSOR_FAIL_LETTER), 1);
    } else {
        rt_thread_mdelay(SENSOR_SETTLE_MS);
        while (g_test_state.host_temp == 0 || g_test_state.host_hum == 0) {
            climate_request();
            rt_thread_mdelay(SENSOR_REPLY_POLL_MS);
        }
        uint8_t tries;
        for (tries = 0; tries < SENSOR_TRIES; tries++) {
            aht10_read(&temp, &hum);
            own_temp = (int8_t)(int)temp;
            own_hum = (uint8_t)(unsigned int)hum;
            rt_kprintf("host_temp = %d, slave_temp = %d\n", own_temp, g_test_state.host_temp);
            rt_kprintf("host_hum = %d, slave_hum = %d\n", own_hum, g_test_state.host_hum);
            int temp_off = g_test_state.host_temp - own_temp;
            int hum_off = g_test_state.host_hum - own_hum;
            if (temp_off >= -SENSOR_TEMP_SLACK && temp_off <= SENSOR_TEMP_SLACK && hum_off >= -SENSOR_HUM_SLACK &&
                hum_off <= SENSOR_HUM_SLACK)
                break;
        }
        if (tries == SENSOR_TRIES) {
            rt_kprintf("sensor_test_fail!\n");
            lcd_glyph_put(SENSOR_GLYPH_POS, lcd_letter_glyph(SENSOR_FAIL_LETTER), 1);
        }
    }
    lcd_right_number_show(own_temp);
    lcd_left_number_show(own_hum);
}
