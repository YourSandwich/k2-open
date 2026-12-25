/* RFID board reference: the bit-banged I2C bus to the tag reader, SCL on PA0 and SDA on PA1 (0x0800560c-0x08005d83).
 * GPLv3. */
#include "app.h"
#include "rfd0.h"

void i2c_gpio_init(void)
{
    rcu_periph_clock_enable(RCU_GPIOA);
    gpio_mode_set(GPIOA, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, GPIO_PIN_0);
    gpio_output_options_set(GPIOA, GPIO_OTYPE_PP, GPIO_OSPEED_3, GPIO_PIN_0);
    gpio_mode_set(GPIOA, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, GPIO_PIN_1);
    gpio_output_options_set(GPIOA, GPIO_OTYPE_PP, GPIO_OSPEED_3, GPIO_PIN_1);
    gpio_bit_set(GPIOA, GPIO_PIN_1);
    gpio_bit_set(GPIOA, GPIO_PIN_0);
}

void i2c_read_byte(uint8_t *data, uint8_t nack)
{
    uint8_t value = 0;
    uint8_t i;

    gpio_mode_set(GPIOA, GPIO_MODE_INPUT, GPIO_PUPD_PULLUP, GPIO_PIN_1);
    for (i = 0; i < 8; i++) {
        value <<= 1;
        gpio_bit_set(GPIOA, GPIO_PIN_0);
        delay_us(1);
        value |= gpio_input_bit_get(GPIOA, GPIO_PIN_1);
        gpio_bit_reset(GPIOA, GPIO_PIN_0);
        delay_us(10);
    }
    *data = value;
    if (nack == 0) {
        gpio_bit_reset(GPIOA, GPIO_PIN_1);
    } else {
        gpio_bit_set(GPIOA, GPIO_PIN_1);
    }
    gpio_mode_set(GPIOA, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, GPIO_PIN_1);
    gpio_output_options_set(GPIOA, GPIO_OTYPE_PP, GPIO_OSPEED_3, GPIO_PIN_1);
    gpio_bit_set(GPIOA, GPIO_PIN_0);
    delay_us(1);
    gpio_bit_reset(GPIOA, GPIO_PIN_0);
}

void i2c_start(void)
{
    delay_us(1);
    gpio_bit_reset(GPIOA, GPIO_PIN_1);
    delay_us(1);
    gpio_bit_reset(GPIOA, GPIO_PIN_0);
    delay_us(1);
}

void i2c_stop(void)
{
    gpio_bit_reset(GPIOA, GPIO_PIN_1);
    delay_us(1);
    gpio_bit_set(GPIOA, GPIO_PIN_0);
    delay_us(1);
    gpio_bit_set(GPIOA, GPIO_PIN_1);
}

void i2c_write_byte(uint8_t data, uint8_t *ack)
{
    uint8_t i;

    gpio_mode_set(GPIOA, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, GPIO_PIN_1);
    gpio_output_options_set(GPIOA, GPIO_OTYPE_PP, GPIO_OSPEED_3, GPIO_PIN_1);
    for (i = 0; i < 8; i++) {
        if (data & 0x80) {
            gpio_bit_set(GPIOA, GPIO_PIN_1);
        } else {
            gpio_bit_reset(GPIOA, GPIO_PIN_1);
        }
        gpio_bit_set(GPIOA, GPIO_PIN_0);
        delay_us(1);
        gpio_bit_reset(GPIOA, GPIO_PIN_0);
        gpio_bit_reset(GPIOA, GPIO_PIN_1);
        data <<= 1;
        delay_us(1);
    }
    gpio_mode_set(GPIOA, GPIO_MODE_INPUT, GPIO_PUPD_NONE, GPIO_PIN_1);
    gpio_bit_set(GPIOA, GPIO_PIN_0);
    delay_us(1);
    *ack = gpio_input_bit_get(GPIOA, GPIO_PIN_1);
    gpio_bit_reset(GPIOA, GPIO_PIN_0);
    gpio_mode_set(GPIOA, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, GPIO_PIN_1);
    gpio_output_options_set(GPIOA, GPIO_OTYPE_PP, GPIO_OSPEED_3, GPIO_PIN_1);
    gpio_bit_reset(GPIOA, GPIO_PIN_1);
}
