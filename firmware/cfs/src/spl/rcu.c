/* CFS board reference: the clock and reset unit's library calls the image holds (0x08022d28-0x08023220). Follows
 * GigaDevice's GD32F30x firmware library, Copyright (c) 2020, GigaDevice Semiconductor Inc. (BSD,
 * firmware/LICENSE.gigadevice), as far as the image's code allows. GPLv3. */
#include "cfs0.h"

FlagStatus rcu_flag_get(uint32_t flag)
{
    return (0U != (RCU_REG_VAL(flag) & BIT(RCU_BIT_POS(flag)))) ? SET : RESET;
}

/* Each oscillator polls its stable flag up to its own count, then reads the flag once more for the result. */
ErrStatus rcu_osci_stab_wait(uint32_t osci)
{
    uint32_t stb_flag, timeout;
    uint32_t stb_cnt = 0U;
    FlagStatus osci_stat = RESET;

    switch (osci) {
    case RCU_HXTAL:
        stb_flag = RCU_FLAG_HXTALSTB;
        timeout = HXTAL_STARTUP_TIMEOUT;
        break;
    case RCU_LXTAL:
        stb_flag = RCU_FLAG_LXTALSTB;
        timeout = LXTAL_STARTUP_TIMEOUT;
        break;
    case RCU_IRC8M:
        stb_flag = RCU_FLAG_IRC8MSTB;
        timeout = IRC8M_STARTUP_TIMEOUT;
        break;
    case RCU_IRC48M:
        stb_flag = RCU_FLAG_IRC48MSTB;
        timeout = OSC_STARTUP_TIMEOUT;
        break;
    case RCU_IRC40K:
        stb_flag = RCU_FLAG_IRC40KSTB;
        timeout = OSC_STARTUP_TIMEOUT;
        break;
    case RCU_PLL_CK:
        stb_flag = RCU_FLAG_PLLSTB;
        timeout = OSC_STARTUP_TIMEOUT;
        break;
    default:
        return ERROR;
    }
    while (RESET == osci_stat && timeout != stb_cnt) {
        osci_stat = rcu_flag_get(stb_flag);
        stb_cnt++;
    }
    return (RESET != rcu_flag_get(stb_flag)) ? SUCCESS : ERROR;
}

void rcu_deinit(void)
{
    RCU_CTL |= RCU_CTL_IRC8MEN;
    (void)rcu_osci_stab_wait(RCU_IRC8M);
    RCU_CFG0 &= RCU_CFG0_SCSS | BIT(29);
    RCU_CTL &= ~(RCU_CTL_HXTALEN | RCU_CTL_CKMEN | RCU_CTL_PLLEN);
    RCU_CTL &= ~RCU_CTL_HXTALBPS;
    RCU_INT = RCU_INT_CLEAR_ALL;
    RCU_CFG1 &= ~(RCU_CFG1_ADCPSC_3 | RCU_CFG1_PLLPRESEL);
}

void rcu_periph_clock_enable(uint32_t periph)
{
    RCU_REG_VAL(periph) |= BIT(RCU_BIT_POS(periph));
}

void rcu_periph_clock_disable(uint32_t periph)
{
    RCU_REG_VAL(periph) &= ~BIT(RCU_BIT_POS(periph));
}

void rcu_periph_clock_sleep_enable(uint32_t periph)
{
    RCU_REG_VAL(periph) |= BIT(RCU_BIT_POS(periph));
}

void rcu_periph_clock_sleep_disable(uint32_t periph)
{
    RCU_REG_VAL(periph) &= ~BIT(RCU_BIT_POS(periph));
}

void rcu_periph_reset_enable(uint32_t periph_reset)
{
    RCU_REG_VAL(periph_reset) |= BIT(RCU_BIT_POS(periph_reset));
}

void rcu_periph_reset_disable(uint32_t periph_reset)
{
    RCU_REG_VAL(periph_reset) &= ~BIT(RCU_BIT_POS(periph_reset));
}

void rcu_bkp_reset_enable(void)
{
    RCU_BDCTL |= RCU_BDCTL_BKPRST;
}

void rcu_bkp_reset_disable(void)
{
    RCU_BDCTL &= ~RCU_BDCTL_BKPRST;
}

void rcu_system_clock_source_config(uint32_t ck_sys)
{
    RCU_CFG0 = (RCU_CFG0 & ~RCU_CFG0_SCS) | ck_sys;
}

uint32_t rcu_system_clock_source_get(void)
{
    return RCU_CFG0 & RCU_CFG0_SCSS;
}

void rcu_ahb_clock_config(uint32_t ck_ahb)
{
    RCU_CFG0 = (RCU_CFG0 & ~RCU_CFG0_AHBPSC) | ck_ahb;
}

void rcu_apb1_clock_config(uint32_t ck_apb1)
{
    RCU_CFG0 = (RCU_CFG0 & ~RCU_CFG0_APB1PSC) | ck_apb1;
}

void rcu_apb2_clock_config(uint32_t ck_apb2)
{
    RCU_CFG0 = (RCU_CFG0 & ~RCU_CFG0_APB2PSC) | ck_apb2;
}

void rcu_ckout0_config(uint32_t ckout0_src)
{
    RCU_CFG0 = (RCU_CFG0 & ~RCU_CFG0_CKOUT0SEL) | ckout0_src;
}

void rcu_pll_config(uint32_t pll_src, uint32_t pll_mul)
{
    uint32_t reg = RCU_CFG0;

    reg &= ~(RCU_CFG0_PLLSEL | RCU_CFG0_PLLMF | RCU_CFG0_PLLMF_4 | RCU_CFG0_PLLMF_5);
    reg |= pll_src | pll_mul;
    RCU_CFG0 = reg;
}

void rcu_pllpresel_config(uint32_t pll_presel)
{
    RCU_CFG1 = (RCU_CFG1 & ~RCU_CFG1_PLLPRESEL) | pll_presel;
}

void rcu_predv0_config(uint32_t predv0_div)
{
    uint32_t reg = RCU_CFG0 & ~RCU_CFG0_PREDV0;

    if (RCU_PREDV0_DIV2 == predv0_div) {
        reg |= RCU_CFG0_PREDV0;
    }
    RCU_CFG0 = reg;
}

/* The prescaler spans CFG0 bits 14-15 and 28 and CFG1 bit 29: values 5 and 7 need bit 28, values 8-11 bit 29; any
 * other value outside 0-3 clears all four. */
void rcu_adc_clock_config(uint32_t adc_psc)
{
    uint32_t reg0 = RCU_CFG0 & ~(RCU_CFG0_ADCPSC_2 | RCU_CFG0_ADCPSC);
    uint32_t reg1 = RCU_CFG1 & ~RCU_CFG1_ADCPSC_3;

    switch (adc_psc) {
    case 0U:
    case 1U:
    case 2U:
    case 3U:
        reg0 |= adc_psc << 14;
        break;
    case 5U:
    case 7U:
        reg0 |= ((adc_psc & ~BIT(2)) << 14) | RCU_CFG0_ADCPSC_2;
        break;
    case 8U:
    case 9U:
    case 10U:
    case 11U:
        reg0 |= (adc_psc & ~(BIT(2) | BIT(3))) << 14;
        reg1 |= RCU_CFG1_ADCPSC_3;
        break;
    default:
        break;
    }
    RCU_CFG0 = reg0;
    RCU_CFG1 = reg1;
}

void rcu_usb_clock_config(uint32_t usb_psc)
{
    RCU_CFG0 = (RCU_CFG0 & ~RCU_CFG0_USBDPSC) | usb_psc;
}

void rcu_rtc_clock_config(uint32_t rtc_clock_source)
{
    RCU_BDCTL = (RCU_BDCTL & ~RCU_BDCTL_RTCSRC) | rtc_clock_source;
}

void rcu_ck48m_clock_config(uint32_t ck48m_clock_source)
{
    RCU_ADDCTL = (RCU_ADDCTL & ~RCU_ADDCTL_CK48MSEL) | ck48m_clock_source;
}

void rcu_all_reset_flag_clear(void)
{
    RCU_RSTSCK |= RCU_RSTSCK_RSTFC;
}

FlagStatus rcu_interrupt_flag_get(uint32_t int_flag)
{
    return (0U != (RCU_REG_VAL(int_flag) & BIT(RCU_BIT_POS(int_flag)))) ? SET : RESET;
}

void rcu_interrupt_flag_clear(uint32_t int_flag_clear)
{
    RCU_REG_VAL(int_flag_clear) |= BIT(RCU_BIT_POS(int_flag_clear));
}

void rcu_interrupt_enable(uint32_t interrupt)
{
    RCU_REG_VAL(interrupt) |= BIT(RCU_BIT_POS(interrupt));
}

void rcu_interrupt_disable(uint32_t interrupt)
{
    RCU_REG_VAL(interrupt) &= ~BIT(RCU_BIT_POS(interrupt));
}

void rcu_lxtal_drive_capability_config(uint32_t lxtal_dricap)
{
    RCU_BDCTL = (RCU_BDCTL & ~RCU_BDCTL_LXTALDRI) | lxtal_dricap;
}

void rcu_osci_on(uint32_t osci)
{
    RCU_REG_VAL(osci) |= BIT(RCU_BIT_POS(osci));
}

void rcu_osci_off(uint32_t osci)
{
    RCU_REG_VAL(osci) &= ~BIT(RCU_BIT_POS(osci));
}

/* The register is read before the enable bit is cleared and written back with it (notes/issues/cfs_firmware.md, the
 * bypass CANDIDATE); only HXTAL and LXTAL have a bypass. */
void rcu_osci_bypass_mode_enable(uint32_t osci)
{
    uint32_t reg;

    switch (osci) {
    case RCU_HXTAL:
        reg = RCU_CTL;
        RCU_CTL &= ~RCU_CTL_HXTALEN;
        RCU_CTL = reg | RCU_CTL_HXTALBPS;
        break;
    case RCU_LXTAL:
        reg = RCU_BDCTL;
        RCU_BDCTL &= ~RCU_BDCTL_LXTALEN;
        RCU_BDCTL = reg | RCU_BDCTL_LXTALBPS;
        break;
    default:
        break;
    }
}

void rcu_osci_bypass_mode_disable(uint32_t osci)
{
    uint32_t reg;

    switch (osci) {
    case RCU_HXTAL:
        reg = RCU_CTL;
        RCU_CTL &= ~RCU_CTL_HXTALEN;
        RCU_CTL = reg & ~RCU_CTL_HXTALBPS;
        break;
    case RCU_LXTAL:
        reg = RCU_BDCTL;
        RCU_BDCTL &= ~RCU_BDCTL_LXTALEN;
        RCU_BDCTL = reg & ~RCU_BDCTL_LXTALBPS;
        break;
    default:
        break;
    }
}

void rcu_hxtal_clock_monitor_enable(void)
{
    RCU_CTL |= RCU_CTL_CKMEN;
}

void rcu_hxtal_clock_monitor_disable(void)
{
    RCU_CTL &= ~RCU_CTL_CKMEN;
}

void rcu_irc8m_adjust_value_set(uint32_t irc8m_adjval)
{
    RCU_CTL = (RCU_CTL & ~RCU_CTL_IRC8MADJ) | ((irc8m_adjval & 0x1FU) << 3);
}

void rcu_deepsleep_voltage_set(uint32_t dsvol)
{
    RCU_DSV = dsvol & RCU_DSV_DSLPVS;
}

/* With the PLL predivider bit set, stock takes HXTAL / 2 as the PLL input whatever source is selected
 * (notes/issues/cfs_firmware.md, the PLL predivider CANDIDATE). */
uint32_t rcu_clock_freq_get(uint32_t clock)
{
    const uint8_t ahb_exp[16] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 6, 7, 8, 9};
    const uint8_t apb1_exp[8] = {0, 0, 0, 0, 1, 2, 3, 4};
    const uint8_t apb2_exp[8] = {0, 0, 0, 0, 1, 2, 3, 4};
    uint32_t cksys_freq, ck_src, pllmf, ahb_freq, apb1_freq, apb2_freq;

    switch ((RCU_CFG0 & RCU_CFG0_SCSS) >> 2) {
    case 1U:
        cksys_freq = HXTAL_VALUE;
        break;
    case 2U:
        if (0U != (RCU_CFG0 & RCU_CFG0_PLLSEL)) {
            ck_src = (0U != (RCU_CFG1 & RCU_CFG1_PLLPRESEL)) ? IRC48M_VALUE : HXTAL_VALUE;
            if (0U != (RCU_CFG0 & RCU_CFG0_PREDV0)) {
                ck_src = HXTAL_VALUE / 2U;
            }
        } else {
            ck_src = IRC8M_VALUE / 2U;
        }
        pllmf = (RCU_CFG0 & RCU_CFG0_PLLMF) >> 18;
        if (0U != (RCU_CFG0 & RCU_CFG0_PLLMF_4)) {
            pllmf |= 0x10U;
        }
        if (0U != (RCU_CFG0 & RCU_CFG0_PLLMF_5)) {
            pllmf |= 0x20U;
        }
        if (pllmf < 15U) {
            pllmf += 2U;
        } else if (pllmf <= 62U) {
            pllmf += 1U;
        } else {
            pllmf = 63U;
        }
        cksys_freq = ck_src * pllmf;
        break;
    default:
        cksys_freq = IRC8M_VALUE;
        break;
    }
    ahb_freq = cksys_freq >> ahb_exp[(RCU_CFG0 & RCU_CFG0_AHBPSC) >> 4];
    apb1_freq = ahb_freq >> apb1_exp[(RCU_CFG0 & RCU_CFG0_APB1PSC) >> 8];
    apb2_freq = ahb_freq >> apb2_exp[(RCU_CFG0 & RCU_CFG0_APB2PSC) >> 11];
    switch (clock) {
    case CK_SYS:
        return cksys_freq;
    case CK_AHB:
        return ahb_freq;
    case CK_APB1:
        return apb1_freq;
    case CK_APB2:
        return apb2_freq;
    default:
        return 0U;
    }
}
