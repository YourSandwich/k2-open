/* RFID board reference: the GPIO driver calls the image makes (0x08004a2c-0x08004bc4). Follows GigaDevice's GD32E23x
 * firmware library, Copyright (c) 2020, GigaDevice Semiconductor Inc. (BSD, firmware/LICENSE.gigadevice), as far as the
 * image's code allows. GPLv3. */
#include "rfd0.h"

void gpio_af_set(uint32_t gpio_periph, uint32_t alt_func_num, uint32_t pin)
{
    uint16_t i;
    uint32_t afrl, afrh;

    afrl = GPIO_AFSEL0(gpio_periph);
    afrh = GPIO_AFSEL1(gpio_periph);
    for (i = 0U; i < 8U; i++) {
        if ((1U << i) & pin) {
            afrl &= ~(0xFU << (4U * i));
            afrl |= (alt_func_num << (4U * i));
        }
    }
    for (i = 8U; i < 16U; i++) {
        if ((1U << i) & pin) {
            afrh &= ~(0xFU << (4U * (i - 8U)));
            afrh |= (alt_func_num << (4U * (i - 8U)));
        }
    }
    GPIO_AFSEL0(gpio_periph) = afrl;
    GPIO_AFSEL1(gpio_periph) = afrh;
}

void gpio_bit_reset(uint32_t gpio_periph, uint32_t pin)
{
    GPIO_BC(gpio_periph) = (uint32_t)pin;
}

void gpio_bit_set(uint32_t gpio_periph, uint32_t pin)
{
    GPIO_BOP(gpio_periph) = (uint32_t)pin;
}

FlagStatus gpio_input_bit_get(uint32_t gpio_periph, uint32_t pin)
{
    if ((uint32_t)RESET != (GPIO_ISTAT(gpio_periph) & (pin))) {
        return SET;
    } else {
        return RESET;
    }
}

void gpio_mode_set(uint32_t gpio_periph, uint32_t mode, uint32_t pull_up_down, uint32_t pin)
{
    uint16_t i;
    uint32_t ctl, pupd;

    ctl = GPIO_CTL(gpio_periph);
    pupd = GPIO_PUD(gpio_periph);
    for (i = 0U; i < 16U; i++) {
        if ((1U << i) & pin) {
            ctl &= ~(0x3U << (2U * i));
            ctl |= (mode << (2U * i));
            pupd &= ~(0x3U << (2U * i));
            pupd |= (pull_up_down << (2U * i));
        }
    }
    GPIO_CTL(gpio_periph) = ctl;
    GPIO_PUD(gpio_periph) = pupd;
}

void gpio_output_options_set(uint32_t gpio_periph, uint8_t otype, uint32_t speed, uint32_t pin)
{
    uint16_t i;
    uint32_t ospeed;

    if (GPIO_OTYPE_OD == otype) {
        GPIO_OMODE(gpio_periph) |= (uint32_t)pin;
    } else {
        GPIO_OMODE(gpio_periph) &= (uint32_t)(~pin);
    }
    ospeed = GPIO_OSPD(gpio_periph);
    for (i = 0U; i < 16U; i++) {
        if ((1U << i) & pin) {
            ospeed &= ~(0x3U << (2U * i));
            ospeed |= (speed << (2U * i));
        }
    }
    GPIO_OSPD(gpio_periph) = ospeed;
}
