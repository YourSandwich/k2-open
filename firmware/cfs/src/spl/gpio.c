/* CFS board reference: the GPIO and AFIO library calls the image holds (0x080236f4-0x08023947). Follows GigaDevice's
 * GD32F30x firmware library, Copyright (c) 2020, GigaDevice Semiconductor Inc. (BSD, firmware/LICENSE.gigadevice), as
 * far as the image's code allows. GPLv3. */
#include "cfs0.h"

void gpio_deinit(uint32_t gpio_periph)
{
    uint32_t periph_reset;

    switch (gpio_periph) {
    case GPIOA:
        periph_reset = RCU_REGIDX_BIT(RCU_APB2RST_OFFSET, 2U);
        break;
    case GPIOB:
        periph_reset = RCU_REGIDX_BIT(RCU_APB2RST_OFFSET, 3U);
        break;
    case GPIOC:
        periph_reset = RCU_REGIDX_BIT(RCU_APB2RST_OFFSET, 4U);
        break;
    case GPIOD:
        periph_reset = RCU_REGIDX_BIT(RCU_APB2RST_OFFSET, 5U);
        break;
    case GPIOE:
        periph_reset = RCU_REGIDX_BIT(RCU_APB2RST_OFFSET, 6U);
        break;
    case GPIOF:
        periph_reset = RCU_REGIDX_BIT(RCU_APB2RST_OFFSET, 7U);
        break;
    case GPIOG:
        periph_reset = RCU_REGIDX_BIT(RCU_APB2RST_OFFSET, 8U);
        break;
    default:
        return;
    }
    rcu_periph_reset_enable(periph_reset);
    rcu_periph_reset_disable(periph_reset);
}

void gpio_afio_deinit(void)
{
    rcu_periph_reset_enable(RCU_REGIDX_BIT(RCU_APB2RST_OFFSET, 0U));
    rcu_periph_reset_disable(RCU_REGIDX_BIT(RCU_APB2RST_OFFSET, 0U));
}

/* Each selected pin gets the mode's low nibble, plus the speed for an output mode; the top speed sets the pin's SPD
 * bit instead. A pull-down or pull-up input also writes the pin's output bit. */
void gpio_init(uint32_t gpio_periph, uint32_t mode, uint32_t speed, uint32_t pin)
{
    uint32_t temp_mode = mode & 0x0FU;
    uint32_t i, reg, shift;

    if (0U != (mode & GPIO_MODE_OUTPUT_FLAG)) {
        if (GPIO_OSPEED_MAX == speed) {
            temp_mode |= 0x03U;
            GPIO_SPD(gpio_periph) |= pin;
        } else {
            temp_mode |= speed;
        }
    }
    for (i = 0U; i < 16U; i++) {
        if (0U == (BIT(i) & pin)) {
            continue;
        }
        shift = 4U * (i & 7U);
        reg = (i < 8U) ? GPIO_CTL0(gpio_periph) : GPIO_CTL1(gpio_periph);
        reg = (reg & ~(0xFU << shift)) | (temp_mode << shift);
        if (GPIO_MODE_IPD == mode) {
            GPIO_BC(gpio_periph) = BIT(i) & pin;
        } else if (GPIO_MODE_IPU == mode) {
            GPIO_BOP(gpio_periph) = BIT(i) & pin;
        }
        if (i < 8U) {
            GPIO_CTL0(gpio_periph) = reg;
        } else {
            GPIO_CTL1(gpio_periph) = reg;
        }
    }
}

void gpio_bit_set(uint32_t gpio_periph, uint32_t pin)
{
    GPIO_BOP(gpio_periph) = pin;
}

void gpio_bit_reset(uint32_t gpio_periph, uint32_t pin)
{
    GPIO_BC(gpio_periph) = pin;
}

void gpio_bit_write(uint32_t gpio_periph, uint32_t pin, uint32_t bit_value)
{
    if (0U != bit_value) {
        GPIO_BOP(gpio_periph) = pin;
    } else {
        GPIO_BC(gpio_periph) = pin;
    }
}

void gpio_port_write(uint32_t gpio_periph, uint32_t data)
{
    GPIO_OCTL(gpio_periph) = data;
}

FlagStatus gpio_input_bit_get(uint32_t gpio_periph, uint32_t pin)
{
    return (0U != (GPIO_ISTAT(gpio_periph) & pin)) ? SET : RESET;
}

uint16_t gpio_input_port_get(uint32_t gpio_periph)
{
    return (uint16_t)GPIO_ISTAT(gpio_periph);
}

FlagStatus gpio_output_bit_get(uint32_t gpio_periph, uint32_t pin)
{
    return (0U != (GPIO_OCTL(gpio_periph) & pin)) ? SET : RESET;
}

uint16_t gpio_output_port_get(uint32_t gpio_periph)
{
    return (uint16_t)GPIO_OCTL(gpio_periph);
}

/* Bits 0-15 of the remap value are its field, shifted by 16 x (bits 21-31) as a register shift (0x0802385a). */
void gpio_pin_remap_config(uint32_t remap, uint32_t newvalue)
{
    uint32_t remap1 = lsl_reg(remap & 0xFFFFU, (remap >> 21) << 4);
    uint32_t temp_mask = (remap & PCF_POSITION_MASK) >> 16;
    uint32_t temp_reg = (0U != (remap & AFIO_PCF1_FIELDS)) ? AFIO_PCF1 : AFIO_PCF0;

    if ((PCF_LOCATION1_MASK | PCF_LOCATION2_MASK) == (remap & (PCF_LOCATION1_MASK | PCF_LOCATION2_MASK))) {
        temp_reg &= ~AFIO_PCF0_SWJ_CFG;
        AFIO_PCF0 &= ~AFIO_PCF0_SWJ_CFG;
    } else if (0U != (remap & PCF_LOCATION2_MASK)) {
        temp_reg &= ~(0x03U << temp_mask);
        temp_reg |= AFIO_PCF0_SWJ_CFG;
    } else {
        temp_reg &= ~remap1;
        temp_reg |= AFIO_PCF0_SWJ_CFG;
    }
    if (0U != newvalue) {
        temp_reg |= remap1;
    }
    if (0U != (remap & AFIO_PCF1_FIELDS)) {
        AFIO_PCF1 = temp_reg;
    } else {
        AFIO_PCF0 = temp_reg;
    }
}

void gpio_exti_source_select(uint32_t output_port, uint32_t output_pin)
{
    uint32_t shift = 4U * (output_pin & 0x03U);
    uint32_t source = 0x0FU << shift;

    if (output_pin < 4U) {
        AFIO_EXTISS0 &= ~source;
        AFIO_EXTISS0 |= output_port << shift;
    } else if (output_pin < 8U) {
        AFIO_EXTISS1 &= ~source;
        AFIO_EXTISS1 |= output_port << shift;
    } else if (output_pin < 12U) {
        AFIO_EXTISS2 &= ~source;
        AFIO_EXTISS2 |= output_port << shift;
    } else {
        AFIO_EXTISS3 &= ~source;
        AFIO_EXTISS3 |= output_port << shift;
    }
}

void gpio_event_output_config(uint32_t output_port, uint32_t output_pin)
{
    AFIO_EC = (AFIO_EC & ~(AFIO_EC_PORT | AFIO_EC_PIN)) | (output_port << 4) | output_pin;
}

void gpio_event_output_enable(void)
{
    AFIO_EC |= AFIO_EC_EOE;
}

void gpio_event_output_disable(void)
{
    AFIO_EC &= ~AFIO_EC_EOE;
}

/* The lock sequence writes key+pins, pins, key+pins, then reads the lock register twice. */
void gpio_pin_lock(uint32_t gpio_periph, uint32_t pin)
{
    uint32_t lock = GPIO_LOCK_LKK | pin;

    GPIO_LOCK(gpio_periph) = lock;
    GPIO_LOCK(gpio_periph) = pin;
    GPIO_LOCK(gpio_periph) = lock;
    (void)GPIO_LOCK(gpio_periph);
    (void)GPIO_LOCK(gpio_periph);
}

void gpio_compensation_config(uint32_t compensation)
{
    AFIO_CPSCTL = (AFIO_CPSCTL & ~AFIO_CPSCTL_CPS_EN) | compensation;
}

FlagStatus gpio_compensation_flag_get(void)
{
    return (0U != (AFIO_CPSCTL & AFIO_CPSCTL_CPS_RDY)) ? SET : RESET;
}
