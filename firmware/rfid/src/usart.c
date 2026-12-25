/* RFID board reference: the USART driver calls the image makes (0x08006f8c-0x080072ae). Follows GigaDevice's GD32E23x
 * firmware library, Copyright (c) 2020, GigaDevice Semiconductor Inc. (BSD, firmware/LICENSE.gigadevice), as far as the
 * image's code allows. GPLv3. */
#include "rfd0.h"

/* The divider from the USART's clock, rounded to nearest; with 8x oversampling (CTL0 bit 15) the fraction halves. */
void usart_baudrate_set(uint32_t usart_periph, uint32_t baudval)
{
    uint32_t uclk = 0U, intdiv = 0U, fradiv = 0U, udiv = 0U;

    switch (usart_periph) {
    case USART0:
        uclk = rcu_clock_freq_get(CK_USART);
        break;
    case USART1:
        uclk = rcu_clock_freq_get(CK_APB1);
        break;
    default:
        break;
    }
    if (USART_CTL0(usart_periph) & BIT(15)) {
        udiv = ((2U * uclk) + baudval / 2U) / baudval;
        intdiv = udiv & 0x0000FFF0U;
        fradiv = (udiv >> 1U) & 0x00000007U;
        USART_BAUD(usart_periph) = ((0x0000FFF0U | 0x0000000FU) & (intdiv | fradiv));
    } else {
        udiv = (uclk + baudval / 2U) / baudval;
        intdiv = udiv & 0x0000FFF0U;
        fradiv = udiv & 0x0000000FU;
        USART_BAUD(usart_periph) = ((0x0000FFF0U | 0x0000000FU) & (intdiv | fradiv));
    }
}

uint16_t usart_data_receive(uint32_t usart_periph)
{
    return (uint16_t)(USART_RDATA(usart_periph) & 0x1FFU);
}

void usart_data_transmit(uint32_t usart_periph, uint32_t data)
{
    USART_TDATA(usart_periph) = (data & 0x1FFU);
}

void usart_deinit(uint32_t usart_periph)
{
    switch (usart_periph) {
    case USART0:
        rcu_periph_reset_enable(RCU_USART0RST);
        rcu_periph_reset_disable(RCU_USART0RST);
        break;
    case USART1:
        rcu_periph_reset_enable(RCU_USART1RST);
        rcu_periph_reset_disable(RCU_USART1RST);
        break;
    default:
        break;
    }
}

void usart_enable(uint32_t usart_periph)
{
    USART_CTL0(usart_periph) |= BIT(0);
}

void usart_flag_clear(uint32_t usart_periph, usart_flag_enum flag)
{
    USART_INTC(usart_periph) |= BIT(USART_BIT_POS(flag));
}

FlagStatus usart_flag_get(uint32_t usart_periph, usart_flag_enum flag)
{
    if (RESET != (USART_REG_VAL(usart_periph, flag) & BIT(USART_BIT_POS(flag)))) {
        return SET;
    } else {
        return RESET;
    }
}

void usart_interrupt_enable(uint32_t usart_periph, uint16_t interrupt)
{
    USART_REG_VAL(usart_periph, interrupt) |= BIT(USART_BIT_POS(interrupt));
}

/* The receive-FIFO flag clears in RFCS; every other interrupt flag through INTC. */
void usart_interrupt_flag_clear(uint32_t usart_periph, usart_interrupt_flag_enum int_flag)
{
    if (USART_INT_FLAG_RFF == int_flag) {
        USART_RFCS(usart_periph) &= (uint32_t)(~BIT(15));
    } else {
        USART_INTC(usart_periph) |= BIT(USART_BIT_POS2(int_flag));
    }
}

FlagStatus usart_interrupt_flag_get(uint32_t usart_periph, usart_interrupt_flag_enum int_flag)
{
    uint32_t intenable = 0U, flagstatus = 0U;

    intenable = (USART_REG_VAL(usart_periph, int_flag) & BIT(USART_BIT_POS(int_flag)));
    flagstatus = (USART_REG_VAL2(usart_periph, int_flag) & BIT(USART_BIT_POS2(int_flag)));
    if (flagstatus && intenable) {
        return SET;
    } else {
        return RESET;
    }
}

void usart_parity_config(uint32_t usart_periph, uint32_t paritycfg)
{
    USART_CTL0(usart_periph) &= ~(BIT(0));
    USART_CTL0(usart_periph) &= ~(BIT(9) | BIT(10));
    USART_CTL0(usart_periph) |= paritycfg;
}

void usart_receive_config(uint32_t usart_periph, uint32_t rxconfig)
{
    USART_CTL0(usart_periph) &= ~BIT(2);
    USART_CTL0(usart_periph) |= rxconfig;
}

void usart_receiver_timeout_enable(uint32_t usart_periph)
{
    USART_CTL1(usart_periph) |= BIT(23);
}

void usart_receiver_timeout_threshold_config(uint32_t usart_periph, uint32_t rtimeout)
{
    USART_RT(usart_periph) &= ~(0x00FFFFFFU);
    USART_RT(usart_periph) |= rtimeout;
}

void usart_stop_bit_set(uint32_t usart_periph, uint32_t stblen)
{
    USART_CTL0(usart_periph) &= ~(BIT(0));
    USART_CTL1(usart_periph) &= ~(3U << 12);
    USART_CTL1(usart_periph) |= stblen;
}

void usart_transmit_config(uint32_t usart_periph, uint32_t txconfig)
{
    USART_CTL0(usart_periph) &= ~BIT(3);
    USART_CTL0(usart_periph) |= txconfig;
}

void usart_word_length_set(uint32_t usart_periph, uint32_t wlen)
{
    USART_CTL0(usart_periph) &= ~(BIT(0));
    USART_CTL0(usart_periph) &= ~BIT(12);
    USART_CTL0(usart_periph) |= wlen;
}
