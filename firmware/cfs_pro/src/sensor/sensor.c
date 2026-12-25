/* CFS Pro main board: temperature and humidity of the chambers, 0x0800eefc-0x0800f29f of cfs6_236. Each chamber has an
 * AHT20 or an SHT30 on two pins of its own. GPLv3. */
#include "app.h"
#include "pins.h"
#include <stdlib.h>

#define SENSORS 4
#define AHT_ADDRESS 0x70
#define SHT_ADDRESS 0x88
#define NO_SENSOR 0xFF

static struct soft_i2c sensor_bus0 = {4, 100, AHT_ADDRESS};
static struct soft_i2c sensor_bus1 = {4, 100, AHT_ADDRESS};
static struct soft_i2c sensor_bus2 = {4, 100, AHT_ADDRESS};
static struct soft_i2c sensor_bus3 = {4, 100, AHT_ADDRESS};
static struct soft_i2c *const sensor_buses[SENSORS] = {&sensor_bus0, &sensor_bus1, &sensor_bus2, &sensor_bus3};

static uint8_t sensor_crc8(const uint8_t *data, int length)
{
    uint8_t crc = 0xFF;

    for (int i = 0; i < length; i++) {
        crc ^= data[i];
        for (uint8_t bit = 0; bit < 8; bit++) {
            if (crc & 0x80)
                crc = crc << 1 ^ 0x31;
            else
                crc <<= 1;
        }
    }
    return crc;
}

static int sht_read(uint8_t id, uint16_t *humidity, int16_t *temperature)
{
    uint8_t data[6];
    int status;

    if (id >= HEAT_CHAMBERS)
        return NO_SENSOR;
    status = soft_i2c_read(sensor_buses[id], data, sizeof(data));
    if (status)
        return status;
    if (sensor_crc8(data, 2) != data[2] || sensor_crc8(data + 3, 2) != data[5])
        return NO_SENSOR;
    uint32_t raw_temperature = data[0] << 8 | data[1];
    uint32_t raw_humidity = data[3] << 8 | data[4];
    if (temperature)
        *temperature = raw_temperature * 1750 / 65535 - 450;
    if (humidity)
        *humidity = raw_humidity * 1000 / 65535;
    return status;
}

void sensor_init(void)
{
    for (int i = 0; i < SENSORS; i++) {
        struct soft_i2c *bus = sensor_buses[i];

        bus->sda = sensor_pins[i].sda;
        bus->scl = sensor_pins[i].scl;
        rt_pin_mode(bus->sda, PIN_OPEN_DRAIN);
        rt_pin_mode(bus->scl, PIN_OPEN_DRAIN);
        rt_pin_write(bus->sda, 1);
        rt_pin_write(bus->scl, 1);
    }
}

static int aht_start(uint8_t id)
{
    if (id >= HEAT_CHAMBERS)
        return NO_SENSOR;
    struct soft_i2c *bus = sensor_buses[id];
    uint8_t command[3] = {0xAC, 0x33, 0x00};

    bus->address = AHT_ADDRESS;
    return soft_i2c_write(bus, command, sizeof(command));
}

static int sht_start(uint8_t id)
{
    if (id >= HEAT_CHAMBERS)
        return NO_SENSOR;
    struct soft_i2c *bus = sensor_buses[id];
    uint8_t command[2] = {0x24, 0x16};

    bus->address = SHT_ADDRESS;
    return soft_i2c_write(bus, command, sizeof(command));
}

/* Asks for a measurement: as an AHT20, then as an SHT30; the address that answered is kept for the reading. */
int sensor_start(uint8_t id)
{
    int status = aht_start(id);

    if (status)
        status = sht_start(id);
    if (status && id < HEAT_CHAMBERS)
        sensor_buses[id]->address = NO_SENSOR;
    return status;
}

/* The AHT20 reads too low in dry air: up to 8 points are added below 40 %, less when it is warm below 1 %. */
static int aht_read(uint8_t id, uint16_t *humidity, int16_t *temperature)
{
    uint8_t data[7];
    int status;

    if (id >= HEAT_CHAMBERS)
        return NO_SENSOR;
    status = soft_i2c_read(sensor_buses[id], data, sizeof(data));
    if (status)
        return status;
    if (sensor_crc8(data, 6) != data[6] || (data[0] & 0x98) != 0x18)
        return NO_SENSOR;
    uint32_t raw_humidity = (data[1] << 12) + (data[2] << 4) + (data[3] >> 4);
    uint32_t raw_temperature = ((data[3] & 0x0F) << 16) + ((data[4] << 8) + data[5]);
    int percent = raw_humidity * 1000 >> 20;
    int16_t degrees = (raw_temperature * 2000 >> 20) - 500;
    *temperature = degrees;
    uint16_t value = percent;
    int16_t more = 0;
    if (percent <= 400) {
        int16_t less = 0;
        more = (400 - percent) / 5;
        if (percent < 10)
            less = degrees * 12 / 800;
        if (more > less)
            more -= less;
    }
    *humidity = value + more;
    return 0;
}

int sensor_read(uint8_t id, uint16_t *humidity, int16_t *temperature)
{
    if (sensor_buses[id]->address == AHT_ADDRESS)
        return aht_read(id, humidity, temperature);
    if (sensor_buses[id]->address == SHT_ADDRESS)
        return sht_read(id, humidity, temperature);
    return NO_SENSOR;
}

static int sen(int argc, char **argv)
{
    uint16_t humidity;
    int16_t temperature;

    if (argc == 2) {
        if (strcmp(argv[1], "init") == 0) {
            sensor_init();
            log_printf(0, "sensor init\n");
            return 0;
        }
    } else if (argc > 2) {
        if (strcmp(argv[1], "start") == 0) {
            int id = (uint8_t)atoi(argv[2]) % SENSORS;
            int status = sensor_start(id);

            log_printf(0, "sensor[%d] start status=%x tick=%d\n", id, status, rt_tick_get());
            return 0;
        }
        if (strcmp(argv[1], "get") == 0) {
            uint8_t id = (uint8_t)atoi(argv[2]) % SENSORS;
            int status = sensor_read(id, &humidity, &temperature);

            if (status == 0)
                log_printf(0, "sensor[%d] get hum_mul10=%d temp_mul10=%d\n", id, humidity, temperature);
            else
                log_printf(0, "sensor[%d] get error status=%d\n", id, status);
            return 0;
        }
        if (strcmp(argv[1], "get_nsht") == 0) {
            uint8_t id = (uint8_t)atoi(argv[2]) % SENSORS;
            int status = sht_read(id, &humidity, &temperature);

            if (status == 0)
                log_printf(0, "sensor[%d] get hum_mul10=%d temp_mul10=%d\n", id, humidity, temperature);
            else
                log_printf(0, "sensor[%d] get error status=%d\n", id, status);
            return 0;
        }
        if (strcmp(argv[1], "eeprom") == 0) {
            uint32_t count = atoi(argv[2]);
            uint8_t data[3] = {0xAC, 0x33, 0x00};

            while (count--) {
                soft_i2c_write(&sensor_bus3, data, 3);
                rt_thread_mdelay(100);
                log_printf(0, "epprom test cnt:%d \n", count);
            }
            return 0;
        }
    }
    log_printf(0, "Usage: \n");
    log_printf(0, "sen <init>  --sensor init\n");
    log_printf(0, "sen <start> <id> --id=0~2\n");
    log_printf(0, "sen <get> <id> --id=0~2\n");
    log_printf(0, "sen <eeprom> <cnt> --run cnt\n");
    return 0;
}
CONSOLE_COMMAND(sen, "sen [init/start/get] [id]");
