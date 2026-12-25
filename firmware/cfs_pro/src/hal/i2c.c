/* CFS Pro main board: I2C on two pins for the humidity sensors and the memory chip, 0x080142b0-0x08014535 of cfs6_236.
 * GPLv3. */
#include "gd32f30x.h"
#include "hal.h"

void i2c_delay(uint32_t us)
{
    volatile int loops = us * (SystemCoreClock / 12000000) - 7;

    if (loops <= 0)
        loops = 1;
    while (loops)
        loops--;
}

void i2c_half(uint32_t us)
{
    i2c_delay((us + 1) >> 1);
}

void i2c_start(struct soft_i2c *bus)
{
    rt_pin_write(bus->sda, 1);
    rt_pin_write(bus->scl, 1);
    i2c_delay(bus->delay_us);
    rt_pin_write(bus->sda, 0);
    i2c_half(bus->delay_us);
    rt_pin_write(bus->scl, 0);
}

/* Lets the clock go up and waits while a device holds it down: -1 when it does for too long. */
int i2c_scl_high(struct soft_i2c *bus)
{
    uint16_t left = bus->stretch;

    rt_pin_write(bus->scl, 1);
    if (!rt_pin_read(bus->scl)) {
        while (!rt_pin_read(bus->scl)) {
            if (left == 0)
                return -1;
            left--;
            i2c_half(bus->delay_us);
        }
    }
    i2c_half(bus->delay_us);
    return 0;
}

void i2c_stop(struct soft_i2c *bus)
{
    rt_pin_write(bus->sda, 0);
    i2c_half(bus->delay_us);
    i2c_scl_high(bus);
    i2c_half(bus->delay_us);
    rt_pin_write(bus->sda, 1);
    i2c_delay(bus->delay_us);
}

/* 1 for an acknowledge, 0 for none, -1 when the clock is held. */
int i2c_read_ack(struct soft_i2c *bus)
{
    uint8_t level;

    rt_pin_write(bus->sda, 1);
    i2c_half(bus->delay_us);
    if (i2c_scl_high(bus) < 0) {
        LOG_W("I2C", "wait ack timeout");
        return -1;
    }
    level = rt_pin_read(bus->sda);
    rt_pin_write(bus->scl, 0);
    return !level;
}

int i2c_write_byte(struct soft_i2c *bus, uint8_t byte)
{
    uint8_t mask = 0x80;

    for (uint8_t bit = 0; bit < 8; bit++) {
        rt_pin_write(bus->scl, 0);
        if (byte & mask)
            rt_pin_write(bus->sda, 1);
        else
            rt_pin_write(bus->sda, 0);
        i2c_half(bus->delay_us);
        int held = i2c_scl_high(bus);
        mask >>= 1;
        if (held < 0)
            return -1;
    }
    rt_pin_write(bus->scl, 0);
    i2c_half(bus->delay_us);
    return i2c_read_ack(bus);
}

int soft_i2c_write(struct soft_i2c *bus, const uint8_t *data, int size)
{
    int ack;

    i2c_start(bus);
    if (i2c_write_byte(bus, bus->address) < 0) {
        i2c_stop(bus);
        return 1;
    }
    while (size--) {
        ack = i2c_write_byte(bus, *data++);
        if (ack == 0 && !(bus->flags & I2C_IGNORE_NACK)) {
            i2c_stop(bus);
            return 1;
        }
    }
    i2c_stop(bus);
    return 0;
}

int soft_i2c_read(struct soft_i2c *bus, uint8_t *data, int size)
{
    uint8_t byte;

    i2c_start(bus);
    if (i2c_write_byte(bus, bus->address | 1) < 0) {
        i2c_stop(bus);
        return 1;
    }
    while (size) {
        rt_pin_write(bus->sda, 1);
        i2c_half(bus->delay_us);
        byte = 0;
        for (uint8_t bit = 0; bit < 8; bit++) {
            byte <<= 1;
            if (i2c_scl_high(bus) < 0)
                goto out;
            if (rt_pin_read(bus->sda))
                byte |= 1;
            rt_pin_write(bus->scl, 0);
            i2c_delay(bus->delay_us);
        }
        *data++ = byte;
        size--;
        if (!(bus->flags & I2C_READ_WITHOUT_ACK)) {
            if (size)
                rt_pin_write(bus->sda, 0);
            else
                rt_pin_write(bus->sda, 1);
            i2c_half(bus->delay_us);
            rt_pin_write(bus->scl, 1);
            i2c_half(bus->delay_us);
            rt_pin_write(bus->scl, 0);
        }
    }
out:
    i2c_stop(bus);
    return 0;
}
