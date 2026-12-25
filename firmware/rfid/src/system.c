/* RFID board reference: the clock start-up the reset handler runs before __main (0x08003f7c, 0x080066d4, 0x080067b8):
 * 8 MHz crystal times 9 through the PLL, 72 MHz, two flash wait states. Follows GigaDevice's GD32E23x firmware
 * library, Copyright (c) 2020, GigaDevice Semiconductor Inc. (BSD, firmware/LICENSE.gigadevice), as far as the image's
 * code allows. GPLv3. */
#include "rfd0.h"

uint32_t SystemCoreClock = 72000000U;

static void system_clock_72m_hxtal(void)
{
    uint32_t timeout = 0U;
    uint32_t stab_flag = 0U;

    RCU_CTL0 |= BIT(16);
    do {
        timeout++;
        stab_flag = (RCU_CTL0 & BIT(17));
    } while ((0U == stab_flag) && (HXTAL_STARTUP_TIMEOUT != timeout));
    if (0U == (RCU_CTL0 & BIT(17))) {
        while (1) {
        }
    }
    FMC_WS = (FMC_WS & (~7U)) | 2U;
    RCU_CFG0 |= 0U;
    RCU_CFG0 |= 0U;
    RCU_CFG0 |= 0U;
    RCU_CFG0 &= ~(BIT(16) | (0xFU << 18) | BIT(27) | BIT(31));
    RCU_CFG0 |= (BIT(16) | (7U << 18));
    RCU_CTL0 |= BIT(24);
    while (0U == (RCU_CTL0 & BIT(25))) {
    }
    RCU_CFG0 &= ~3U;
    RCU_CFG0 |= 2U;
    while (8U != (RCU_CFG0 & 0xCU)) {
    }
}

static void system_clock_config(void)
{
    system_clock_72m_hxtal();
}

void SystemInit(void)
{
    RCU_CTL0 |= BIT(0);
    while (0U == (RCU_CTL0 & BIT(1))) {
    }
    /* The AHB divider steps through /2 and /4, a short wait after each, before the clock source changes. */
    do {
        uint32_t i;
        RCU_CFG0 |= 0x80U;
        for (i = 0U; i < 0x80U; i++) {
        }
        RCU_CFG0 |= 0x90U;
        for (i = 0U; i < 0x80U; i++) {
        }
    } while (0);
    RCU_CFG0 &= ~3U;
    RCU_CTL0 &= ~(BIT(16) | BIT(18) | BIT(19) | BIT(24));
    RCU_CFG0 &= 0x08FF000CU;
    RCU_CFG0 &= ~(BIT(16) | (0xFU << 18) | BIT(27) | BIT(31));
    RCU_CFG1 &= ~0xFU;
    RCU_CFG2 &= ~0x103U;
    RCU_CFG2 &= ~BIT(16);
    RCU_CFG2 &= ~BIT(31);
    RCU_CTL1 &= ~BIT(0);
    RCU_INT = 0x00000000U;
    system_clock_config();
    nvic_vector_table_set(NVIC_VECTTAB_FLASH, 0U);
}
