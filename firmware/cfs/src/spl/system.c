/* CFS board reference: SystemInit, the 120 MHz clock setup it ends in and SystemCoreClockUpdate
 * (0x080226ec-0x08022869). Follows system_gd32f30x.c in GigaDevice's library, Copyright (c) 2012 ARM LIMITED (BSD,
 * firmware/LICENSE.gigadevice). GPLv3. */
#include "cfs0.h"

/* HXTAL 8 MHz / 2 x 30 = 120 MHz on the PLL, the core LDO and high-drive mode on, then the PLL as system clock. A
 * crystal that never starts stops here for good, as stock does (0x08022710). */
static void system_clock_120m_hxtal(void)
{
    uint32_t timeout = 0U;
    uint32_t stab_flag = 0U;

    RCU_CTL |= RCU_CTL_HXTALEN;
    do {
        stab_flag = RCU_CTL & RCU_CTL_HXTALSTB;
        timeout++;
    } while (0U == stab_flag && HXTAL_STARTUP_TIMEOUT != timeout);
    if (0U == (RCU_CTL & RCU_CTL_HXTALSTB)) {
        for (;;) {
        }
    }
    RCU_APB1EN |= RCU_APB1EN_PMUEN;
    PMU_CTL |= PMU_CTL_LDOVS;
    RCU_CFG0 |= RCU_AHB_CKSYS_DIV1;
    RCU_CFG0 |= RCU_APB2_CKAHB_DIV1;
    RCU_CFG0 |= RCU_APB1_CKAHB_DIV2;
    RCU_CFG0 &= ~(RCU_CFG0_PLLSEL | RCU_CFG0_PREDV0);
    RCU_CFG0 |= RCU_CFG0_PLLSEL | RCU_CFG0_PREDV0;
    RCU_CFG0 &= ~(RCU_CFG0_PLLMF | RCU_CFG0_PLLMF_4 | RCU_CFG0_PLLMF_5);
    RCU_CFG0 |= RCU_PLL_MUL30;
    RCU_CTL |= RCU_CTL_PLLEN;
    while (0U == (RCU_CTL & RCU_CTL_PLLSTB)) {
    }
    PMU_CTL |= PMU_CTL_HDEN;
    while (0U == (PMU_CS & PMU_CS_HDRF)) {
    }
    PMU_CTL |= PMU_CTL_HDS;
    while (0U == (PMU_CS & PMU_CS_HDSRF)) {
    }
    RCU_CFG0 &= ~RCU_CFG0_SCS;
    RCU_CFG0 |= RCU_CKSYSSRC_PLL;
    while (0U == (RCU_CFG0 & RCU_SCSS_PLL)) {
    }
}

void SystemInit(void)
{
    volatile uint32_t i;

    SCB_CPACR |= SCB_CPACR_CP10_CP11_FULL;
    RCU_CTL |= RCU_CTL_IRC8MEN;
    RCU_CFG0 |= RCU_AHB_CKSYS_DIV2;
    for (i = 0U; i < 20000U; i++) {
    }
    RCU_CFG0 = 0U;
    RCU_CFG1 = 0U;
    RCU_CTL &= ~(RCU_CTL_HXTALEN | RCU_CTL_CKMEN | RCU_CTL_PLLEN);
    RCU_INT = RCU_INT_CLEAR_ALL;
    RCU_CTL &= ~RCU_CTL_HXTALBPS;
    system_clock_120m_hxtal();
}

/* Unlike rcu_clock_freq_get, a PLL factor over 61 reads as 63 here (0x08022860). */
void SystemCoreClockUpdate(void)
{
    const uint8_t ahb_exp[16] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 6, 7, 8, 9};
    uint32_t cksys_freq, ck_src, pllmf;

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
        pllmf += (pllmf < 15U) ? 2U : 1U;
        if (pllmf > 61U) {
            pllmf = 63U;
        }
        cksys_freq = ck_src * pllmf;
        break;
    default:
        cksys_freq = IRC8M_VALUE;
        break;
    }
    SystemCoreClock = cksys_freq >> ahb_exp[(RCU_CFG0 & RCU_CFG0_AHBPSC) >> 4];
}
