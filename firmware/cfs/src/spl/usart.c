/* CFS board reference: the USART's library calls the image holds (0x08023240-0x080235e9). Follows GigaDevice's
 * GD32F30x firmware library, Copyright (c) 2020, GigaDevice Semiconductor Inc. (BSD, firmware/LICENSE.gigadevice), as
 * far as the image's code allows. GPLv3. */
#include "cfs0.h"

void usart_deinit(uint32_t usart_periph)
{
    uint32_t periph_reset;

    switch (usart_periph) {
    case USART0:
        periph_reset = RCU_REGIDX_BIT(RCU_APB2RST_OFFSET, 14U);
        break;
    case USART1:
        periph_reset = RCU_REGIDX_BIT(RCU_APB1RST_OFFSET, 17U);
        break;
    case USART2:
        periph_reset = RCU_REGIDX_BIT(RCU_APB1RST_OFFSET, 18U);
        break;
    case UART3:
        periph_reset = RCU_REGIDX_BIT(RCU_APB1RST_OFFSET, 19U);
        break;
    case UART4:
        periph_reset = RCU_REGIDX_BIT(RCU_APB1RST_OFFSET, 20U);
        break;
    default:
        return;
    }
    rcu_periph_reset_enable(periph_reset);
    rcu_periph_reset_disable(periph_reset);
}

/* USART0 runs on APB2, the others on APB1; an unknown port divides a clock of 0. A baud rate of 0 writes 0, the
 * result of the core's unsigned divide by zero, where C has no result. */
void usart_baudrate_set(uint32_t usart_periph, uint32_t baudval)
{
    uint32_t uclk = 0U;

    switch (usart_periph) {
    case USART0:
        uclk = rcu_clock_freq_get(CK_APB2);
        break;
    case USART1:
    case USART2:
    case UART3:
    case UART4:
        uclk = rcu_clock_freq_get(CK_APB1);
        break;
    default:
        break;
    }
    USART_BAUD(usart_periph) = (0U == baudval) ? 0U : ((uclk + baudval / 2U) / baudval) & 0xFFFFU;
}

void usart_parity_config(uint32_t usart_periph, uint32_t paritycfg)
{
    USART_CTL0(usart_periph) &= ~USART_CTL0_PM;
    USART_CTL0(usart_periph) |= paritycfg;
}

void usart_word_length_set(uint32_t usart_periph, uint32_t wlen)
{
    USART_CTL0(usart_periph) &= ~USART_CTL0_WL;
    USART_CTL0(usart_periph) |= wlen;
}

void usart_stop_bit_set(uint32_t usart_periph, uint32_t stblen)
{
    USART_CTL1(usart_periph) &= ~USART_CTL1_STB;
    USART_CTL1(usart_periph) |= stblen;
}

void usart_enable(uint32_t usart_periph)
{
    USART_CTL0(usart_periph) |= USART_CTL0_UEN;
}

void usart_disable(uint32_t usart_periph)
{
    USART_CTL0(usart_periph) &= ~USART_CTL0_UEN;
}

void usart_transmit_config(uint32_t usart_periph, uint32_t txconfig)
{
    USART_CTL0(usart_periph) = (USART_CTL0(usart_periph) & ~USART_CTL0_TEN) | txconfig;
}

void usart_receive_config(uint32_t usart_periph, uint32_t rxconfig)
{
    USART_CTL0(usart_periph) = (USART_CTL0(usart_periph) & ~USART_CTL0_REN) | rxconfig;
}

void usart_data_first_config(uint32_t usart_periph, uint32_t msbf)
{
    USART_CTL3(usart_periph) &= ~USART_CTL3_MSBF;
    USART_CTL3(usart_periph) |= msbf;
}

void usart_invert_config(uint32_t usart_periph, uint32_t invertpara)
{
    switch (invertpara) {
    case USART_DINV_ENABLE:
        USART_CTL3(usart_periph) |= USART_CTL3_DINV;
        break;
    case USART_DINV_DISABLE:
        USART_CTL3(usart_periph) &= ~USART_CTL3_DINV;
        break;
    case USART_TXPIN_ENABLE:
        USART_CTL3(usart_periph) |= USART_CTL3_TINV;
        break;
    case USART_TXPIN_DISABLE:
        USART_CTL3(usart_periph) &= ~USART_CTL3_TINV;
        break;
    case USART_RXPIN_ENABLE:
        USART_CTL3(usart_periph) |= USART_CTL3_RINV;
        break;
    case USART_RXPIN_DISABLE:
        USART_CTL3(usart_periph) &= ~USART_CTL3_RINV;
        break;
    default:
        break;
    }
}

void usart_receiver_timeout_enable(uint32_t usart_periph)
{
    USART_CTL3(usart_periph) |= USART_CTL3_RTEN;
}

void usart_receiver_timeout_disable(uint32_t usart_periph)
{
    USART_CTL3(usart_periph) &= ~USART_CTL3_RTEN;
}

void usart_receiver_timeout_threshold_config(uint32_t usart_periph, uint32_t rtimeout)
{
    USART_RT(usart_periph) &= ~USART_RT_RT;
    USART_RT(usart_periph) |= rtimeout;
}

void usart_data_transmit(uint32_t usart_periph, uint32_t data)
{
    USART_DATA(usart_periph) = data & USART_DATA_DATA;
}

uint16_t usart_data_receive(uint32_t usart_periph)
{
    return (uint16_t)(USART_DATA(usart_periph) & USART_DATA_DATA);
}

void usart_address_config(uint32_t usart_periph, uint32_t addr)
{
    USART_CTL1(usart_periph) &= ~USART_CTL1_ADDR;
    USART_CTL1(usart_periph) |= addr & USART_CTL1_ADDR;
}

void usart_mute_mode_enable(uint32_t usart_periph)
{
    USART_CTL0(usart_periph) |= USART_CTL0_RWU;
}

void usart_mute_mode_disable(uint32_t usart_periph)
{
    USART_CTL0(usart_periph) &= ~USART_CTL0_RWU;
}

void usart_mute_mode_wakeup_config(uint32_t usart_periph, uint32_t wmethod)
{
    USART_CTL0(usart_periph) &= ~USART_CTL0_WM;
    USART_CTL0(usart_periph) |= wmethod;
}

void usart_lin_mode_enable(uint32_t usart_periph)
{
    USART_CTL1(usart_periph) |= USART_CTL1_LMEN;
}

void usart_lin_mode_disable(uint32_t usart_periph)
{
    USART_CTL1(usart_periph) &= ~USART_CTL1_LMEN;
}

void usart_lin_break_detection_length_config(uint32_t usart_periph, uint32_t lblen)
{
    USART_CTL1(usart_periph) &= ~USART_CTL1_LBLEN;
    USART_CTL1(usart_periph) |= lblen & USART_CTL1_LBLEN;
}

void usart_send_break(uint32_t usart_periph)
{
    USART_CTL0(usart_periph) |= USART_CTL0_SBKCMD;
}

void usart_halfduplex_enable(uint32_t usart_periph)
{
    USART_CTL2(usart_periph) |= USART_CTL2_HDEN;
}

void usart_halfduplex_disable(uint32_t usart_periph)
{
    USART_CTL2(usart_periph) &= ~USART_CTL2_HDEN;
}

void usart_synchronous_clock_enable(uint32_t usart_periph)
{
    USART_CTL1(usart_periph) |= USART_CTL1_CKEN;
}

void usart_synchronous_clock_disable(uint32_t usart_periph)
{
    USART_CTL1(usart_periph) &= ~USART_CTL1_CKEN;
}

void usart_synchronous_clock_config(uint32_t usart_periph, uint32_t clen, uint32_t cph, uint32_t cpl)
{
    uint32_t ctl = USART_CTL1(usart_periph) & ~(USART_CTL1_CLEN | USART_CTL1_CPH | USART_CTL1_CPL);

    USART_CTL1(usart_periph) = ctl | (clen & USART_CTL1_CLEN) | (cph & USART_CTL1_CPH) | (cpl & USART_CTL1_CPL);
}

void usart_guard_time_config(uint32_t usart_periph, uint32_t guat)
{
    USART_GP(usart_periph) &= ~USART_GP_GUAT;
    USART_GP(usart_periph) |= (guat << 8) & USART_GP_GUAT;
}

void usart_smartcard_mode_enable(uint32_t usart_periph)
{
    USART_CTL2(usart_periph) |= USART_CTL2_SCEN;
}

void usart_smartcard_mode_disable(uint32_t usart_periph)
{
    USART_CTL2(usart_periph) &= ~USART_CTL2_SCEN;
}

void usart_smartcard_mode_nack_enable(uint32_t usart_periph)
{
    USART_CTL2(usart_periph) |= USART_CTL2_NKEN;
}

void usart_smartcard_mode_nack_disable(uint32_t usart_periph)
{
    USART_CTL2(usart_periph) &= ~USART_CTL2_NKEN;
}

void usart_smartcard_autoretry_config(uint32_t usart_periph, uint32_t scrtnum)
{
    USART_CTL3(usart_periph) &= ~USART_CTL3_SCRTNUM;
    USART_CTL3(usart_periph) |= (scrtnum << 1) & USART_CTL3_SCRTNUM;
}

void usart_block_length_config(uint32_t usart_periph, uint32_t bl)
{
    USART_RT(usart_periph) &= ~USART_RT_BL;
    USART_RT(usart_periph) |= bl << 24;
}

void usart_irda_mode_enable(uint32_t usart_periph)
{
    USART_CTL2(usart_periph) |= USART_CTL2_IREN;
}

void usart_irda_mode_disable(uint32_t usart_periph)
{
    USART_CTL2(usart_periph) &= ~USART_CTL2_IREN;
}

void usart_prescaler_config(uint32_t usart_periph, uint32_t psc)
{
    USART_GP(usart_periph) &= ~USART_GP_PSC;
    USART_GP(usart_periph) |= psc;
}

void usart_irda_lowpower_config(uint32_t usart_periph, uint32_t irlp)
{
    USART_CTL2(usart_periph) &= ~USART_CTL2_IRLP;
    USART_CTL2(usart_periph) |= irlp & USART_CTL2_IRLP;
}

void usart_hardware_flow_rts_config(uint32_t usart_periph, uint32_t rtsconfig)
{
    USART_CTL2(usart_periph) = (USART_CTL2(usart_periph) & ~USART_CTL2_RTSEN) | rtsconfig;
}

void usart_hardware_flow_cts_config(uint32_t usart_periph, uint32_t ctsconfig)
{
    USART_CTL2(usart_periph) = (USART_CTL2(usart_periph) & ~USART_CTL2_CTSEN) | ctsconfig;
}

void usart_dma_receive_config(uint32_t usart_periph, uint32_t dmacmd)
{
    USART_CTL2(usart_periph) = (USART_CTL2(usart_periph) & ~USART_CTL2_DENR) | dmacmd;
}

void usart_dma_transmit_config(uint32_t usart_periph, uint32_t dmacmd)
{
    USART_CTL2(usart_periph) = (USART_CTL2(usart_periph) & ~USART_CTL2_DENT) | dmacmd;
}

FlagStatus usart_flag_get(uint32_t usart_periph, uint32_t flag)
{
    return (0U != (USART_REG_VAL(usart_periph, flag) & BIT(USART_BIT_POS(flag)))) ? SET : RESET;
}

void usart_flag_clear(uint32_t usart_periph, uint32_t flag)
{
    USART_REG_VAL(usart_periph, flag) &= ~BIT(USART_BIT_POS(flag));
}

void usart_interrupt_enable(uint32_t usart_periph, uint32_t interrupt)
{
    USART_REG_VAL(usart_periph, interrupt) |= BIT(USART_BIT_POS(interrupt));
}

void usart_interrupt_disable(uint32_t usart_periph, uint32_t interrupt)
{
    USART_REG_VAL(usart_periph, interrupt) &= ~BIT(USART_BIT_POS(interrupt));
}

/* Only here does stock take the flag register's offset from the value's low half (0x080235aa). */
FlagStatus usart_interrupt_flag_get(uint32_t usart_periph, uint32_t int_flag)
{
    uint32_t flagstatus = USART_REG_VAL(usart_periph, int_flag & 0xFFFFU) & BIT(USART_BIT_POS(int_flag));
    uint32_t intenable = USART_REG_VAL2(usart_periph, int_flag) & BIT(USART_BIT_POS2(int_flag));

    return (0U != intenable && 0U != flagstatus) ? SET : RESET;
}

void usart_interrupt_flag_clear(uint32_t usart_periph, uint32_t int_flag)
{
    USART_REG_VAL2(usart_periph, int_flag) &= ~BIT(USART_BIT_POS2(int_flag));
}
