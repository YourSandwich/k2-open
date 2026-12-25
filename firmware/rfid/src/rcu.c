/* RFID board reference: the clock and reset unit's driver calls the image makes (0x08004f2c-0x080052b4). Follows
 * GigaDevice's GD32E23x firmware library, Copyright (c) 2020, GigaDevice Semiconductor Inc. (BSD,
 * firmware/LICENSE.gigadevice), as far as the image's code allows. GPLv3. */
#include "rfd0.h"

void rcu_all_reset_flag_clear(void)
{
    RCU_RSTSCK |= BIT(24);
}

/* The clock of one bus or peripheral, from the source, PLL and divider settings it reads back. */
uint32_t rcu_clock_freq_get(rcu_clock_freq_enum clock)
{
    uint32_t sws = 0U, adcps = 0U, adcps2 = 0U, ck_freq = 0U;
    uint32_t cksys_freq = 0U, ahb_freq = 0U, apb1_freq = 0U;
    uint32_t apb2_freq = 0U, adc_freq = 0U, usart_freq = 0U;
    uint32_t pllmf = 0U, pllmf4 = 0U, pllsel = 0U, prediv = 0U, idx = 0U, clk_exp = 0U;
    const uint8_t ahb_exp[16] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 6, 7, 8, 9};
    const uint8_t apb1_exp[8] = {0, 0, 0, 0, 1, 2, 3, 4};
    const uint8_t apb2_exp[8] = {0, 0, 0, 0, 1, 2, 3, 4};

    sws = (RCU_CFG0 & 0xCU) >> 2;
    switch (sws) {
    case 0U:
        cksys_freq = IRC8M_VALUE;
        break;
    case 1U:
        cksys_freq = HXTAL_VALUE;
        break;
    case 2U:
        pllmf = (RCU_CFG0 & (0xFU << 18)) >> 18;
        pllmf4 = (RCU_CFG0 & BIT(27)) >> 27;
        if (1U == pllmf4) {
            pllmf += 17U;
        } else if (15U == pllmf) {
            pllmf = 16U;
        } else {
            pllmf += 2U;
        }
        pllsel = (RCU_CFG0 & BIT(16)) >> 16;
        if (0U != pllsel) {
            prediv = (RCU_CFG1 & 0xFU) + 1U;
            cksys_freq = (HXTAL_VALUE / prediv) * pllmf;
        } else {
            cksys_freq = (IRC8M_VALUE >> 1) * pllmf;
        }
        break;
    default:
        cksys_freq = IRC8M_VALUE;
        break;
    }
    idx = (RCU_CFG0 & 0xF0U) >> 4;
    clk_exp = ahb_exp[idx];
    ahb_freq = cksys_freq >> clk_exp;
    idx = (RCU_CFG0 & 0x700U) >> 8;
    clk_exp = apb1_exp[idx];
    apb1_freq = ahb_freq >> clk_exp;
    idx = (RCU_CFG0 & 0x3800U) >> 11;
    clk_exp = apb2_exp[idx];
    apb2_freq = ahb_freq >> clk_exp;
    switch (clock) {
    case CK_SYS:
        ck_freq = cksys_freq;
        break;
    case CK_AHB:
        ck_freq = ahb_freq;
        break;
    case CK_APB1:
        ck_freq = apb1_freq;
        break;
    case CK_APB2:
        ck_freq = apb2_freq;
        break;
    case CK_ADC:
        if (BIT(8) != (RCU_CFG2 & BIT(8))) {
            if (BIT(16) != (RCU_CFG2 & BIT(16))) {
                adc_freq = IRC28M_VALUE / 2U;
            } else {
                adc_freq = IRC28M_VALUE;
            }
        } else {
            adcps = (RCU_CFG0 & 0xC000U) >> 14;
            adcps2 = (RCU_CFG2 & BIT(31)) >> 31;
            switch (adcps) {
            case 0U:
                if (0U == adcps2) {
                    adc_freq = apb2_freq / 2U;
                } else {
                    adc_freq = ahb_freq / 3U;
                }
                break;
            case 1U:
                if (0U == adcps2) {
                    adc_freq = apb2_freq / 4U;
                } else {
                    adc_freq = ahb_freq / 5U;
                }
                break;
            case 2U:
                if (0U == adcps2) {
                    adc_freq = apb2_freq / 6U;
                } else {
                    adc_freq = ahb_freq / 7U;
                }
                break;
            case 3U:
                if (0U == adcps2) {
                    adc_freq = apb2_freq / 8U;
                } else {
                    adc_freq = ahb_freq / 9U;
                }
                break;
            default:
                break;
            }
        }
        ck_freq = adc_freq;
        break;
    case CK_USART:
        if (0U == (RCU_CFG2 & 3U)) {
            usart_freq = apb2_freq;
        } else if (1U == (RCU_CFG2 & 3U)) {
            usart_freq = cksys_freq;
        } else if (2U == (RCU_CFG2 & 3U)) {
            usart_freq = LXTAL_VALUE;
        } else if (3U == (RCU_CFG2 & 3U)) {
            usart_freq = IRC8M_VALUE;
        } else {
        }
        ck_freq = usart_freq;
        break;
    default:
        break;
    }
    return ck_freq;
}

FlagStatus rcu_flag_get(rcu_flag_enum flag)
{
    if (RESET != (RCU_REG_VAL(flag) & BIT(RCU_BIT_POS(flag)))) {
        return SET;
    } else {
        return RESET;
    }
}

void rcu_periph_clock_enable(rcu_periph_enum periph)
{
    RCU_REG_VAL(periph) |= BIT(RCU_BIT_POS(periph));
}

void rcu_periph_reset_disable(rcu_periph_reset_enum periph_reset)
{
    RCU_REG_VAL(periph_reset) &= ~BIT(RCU_BIT_POS(periph_reset));
}

void rcu_periph_reset_enable(rcu_periph_reset_enum periph_reset)
{
    RCU_REG_VAL(periph_reset) |= BIT(RCU_BIT_POS(periph_reset));
}
