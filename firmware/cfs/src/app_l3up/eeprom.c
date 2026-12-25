/* cfs0 app: the BL24C16 EEPROM's reads, page writes and bus check over its two software I2C pins, its write and
 * read-back test, its bus init (up to three tests, the last result kept), and the 16-byte block at 0x60 whose store
 * clears the RFID authentication. */
#include "app_l3up.h"

#define EEPROM_SCL 69
#define EEPROM_SDA 70
#define EEPROM_WRITE 0xa0
#define EEPROM_READ 0xa1
#define EEPROM_PAGE_MASK 0xf
#define EEPROM_ACK_TRIES 1000
#define PIN_MODE_INPUT 1
#define PIN_MODE_OUTPUT_OD 4
#define EEPROM_TEST_ADDR 0x7f0
#define EEPROM_TEST_WORD 0xdeadbeefu
#define EEPROM_TEST_OTHER 0xbaadf00du
#define EEPROM_TEST_NO_BUS 1
#define EEPROM_TEST_MISMATCH 2
#define EEPROM_AUTH_BLOCK_ADDR 0x60
#define EEPROM_AUTH_BLOCK_SIZE 16
#define EEPROM_IDLE_MS 1
#define EEPROM_INIT_TESTS 3

static uint8_t device_byte(uint16_t addr)
{
    return (uint8_t)(EEPROM_WRITE | ((addr >> 8) & 7) << 1);
}

static uint8_t read_byte(void)
{
    uint8_t byte = 0;

    rt_pin_mode(EEPROM_SDA, PIN_MODE_INPUT);
    for (int bit = 0; bit < 8; bit++) {
        rt_pin_write(EEPROM_SCL, 0);
        rt_hw_us_delay(1);
        rt_pin_write(EEPROM_SCL, 1);
        byte = (uint8_t)(byte << 1);
        if (rt_pin_read(EEPROM_SDA))
            byte++;
        rt_hw_us_delay(1);
    }
    return byte;
}

static int ack_poll_failed(uint8_t device)
{
    uint16_t tries = 0;

    do {
        eeprom_i2c_start();
        eeprom_i2c_write_byte(device);
        if (eeprom_i2c_ack_wait() == 0)
            break;
        tries++;
    } while (tries < EEPROM_ACK_TRIES);
    return tries == EEPROM_ACK_TRIES;
}

int eeprom_read(uint16_t addr, uint8_t *buf, uint16_t len)
{
    eeprom_i2c_start();
    eeprom_i2c_write_byte(device_byte(addr));
    if (eeprom_i2c_ack_wait())
        goto fail;
    eeprom_i2c_write_byte((uint8_t)addr);
    if (eeprom_i2c_ack_wait())
        goto fail;
    eeprom_i2c_start();
    eeprom_i2c_write_byte(EEPROM_READ);
    if (eeprom_i2c_ack_wait())
        goto fail;
    for (uint16_t i = 0; i < len; i++) {
        int more = i != len - 1;
        uint8_t byte = read_byte();
        if (more)
            eeprom_i2c_ack();
        else
            eeprom_i2c_nack();
        buf[i] = byte;
    }
    eeprom_i2c_stop();
    return 0;
fail:
    eeprom_i2c_stop();
    return 1;
}

int eeprom_write(uint16_t addr, const uint8_t *data, uint16_t len)
{
    uint16_t at = addr;

    for (uint16_t i = 0; i < len; i++, at++) {
        if (i == 0 || (at & EEPROM_PAGE_MASK) == 0) {
            eeprom_i2c_stop();
            if (ack_poll_failed(device_byte(at)))
                goto fail;
            eeprom_i2c_write_byte((uint8_t)at);
            if (eeprom_i2c_ack_wait())
                goto fail;
        }
        eeprom_i2c_write_byte(data[i]);
        if (eeprom_i2c_ack_wait())
            goto fail;
    }
    eeprom_i2c_stop();
    if (ack_poll_failed(device_byte(addr)))
        goto fail;
    eeprom_i2c_stop();
    return 0;
fail:
    eeprom_i2c_stop();
    return 1;
}

int eeprom_bus_check(void)
{
    rt_pin_mode(EEPROM_SDA, PIN_MODE_INPUT);
    rt_pin_mode(EEPROM_SCL, PIN_MODE_INPUT);
    uint8_t sda = (uint8_t)rt_pin_read(EEPROM_SDA);
    uint8_t scl = (uint8_t)rt_pin_read(EEPROM_SCL);
    rt_pin_mode(EEPROM_SDA, PIN_MODE_OUTPUT_OD);
    rt_pin_mode(EEPROM_SCL, PIN_MODE_OUTPUT_OD);
    rt_kprintf("sda=%d, scl=%d\n", sda, scl);
    if (sda && scl) {
        eeprom_i2c_start();
        eeprom_i2c_write_byte(EEPROM_WRITE);
        int nack = eeprom_i2c_ack_wait();
        eeprom_i2c_stop();
        if (nack == 0)
            return 1;
    }
    return 0;
}

int eeprom_rw_test(void)
{
    uint32_t got = 0, put;

    if (!eeprom_bus_check())
        return EEPROM_TEST_NO_BUS;
    eeprom_read(EEPROM_TEST_ADDR, (uint8_t *)&got, sizeof got);
    put = got == EEPROM_TEST_WORD ? EEPROM_TEST_OTHER : EEPROM_TEST_WORD;
    eeprom_write(EEPROM_TEST_ADDR, (const uint8_t *)&put, sizeof put);
    eeprom_read(EEPROM_TEST_ADDR, (uint8_t *)&got, sizeof got);
    return got == put ? 0 : EEPROM_TEST_MISMATCH;
}

int eeprom_auth_block_store(const uint8_t *block)
{
    eeprom_write(EEPROM_AUTH_BLOCK_ADDR, block, EEPROM_AUTH_BLOCK_SIZE);
    rfid_key_cached = 0;
    return 0;
}

static void eeprom_bus_idle(void)
{
    rt_pin_mode(EEPROM_SDA, PIN_MODE_OUTPUT_OD);
    rt_pin_mode(EEPROM_SCL, PIN_MODE_OUTPUT_OD);
    rt_pin_write(EEPROM_SCL, 1);
    rt_pin_write(EEPROM_SDA, 1);
    rt_thread_mdelay(EEPROM_IDLE_MS);
}

int eeprom_bus_init(void)
{
    int result = 0;
    eeprom_bus_idle();
    for (uint8_t tests = 0; tests < EEPROM_INIT_TESTS; tests++) {
        result = eeprom_rw_test();
        if (result == 0)
            break;
        eeprom_bus_idle();
    }
    g_init_flags.eeprom = (uint8_t)result;
    return 0;
}
