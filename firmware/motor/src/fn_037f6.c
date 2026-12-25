/* mot_023 0x37f6, HAL slot +0x88: runs the core from the crystal through the PLL, then reads back from the clock
 * registers what the core really got and keeps both in the object. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

enum { ON_CRYSTAL = 0x04, ON_PLL = 0x08 }; /* the clock switch's answer, RCC_SWS */

void hal_clock_init(Mcu *self)
{
    uint32_t crystal = self->hse;
    uint32_t factor = self->sysclk / crystal;
    uint32_t factor_bits = 0;

    /* The PLL's factor field counts from 2. */
    self->pll_mult = factor;
    if (factor > 1) {
        factor_bits = (factor - 2) << 18;
    }
    self->pllmul_cfg = factor_bits;

    volatile uint32_t tries = 0, ready = 0;

    RCC->CTLR |= RCC_HSEON;
    do {
        ready = RCC->CTLR & RCC_HSERDY;
        tries++;
    } while (ready == 0 && tries != HSE_STARTUP_TIMEOUT);
    if (RCC->CTLR & RCC_HSERDY) {
        ready = 1;
    } else {
        ready = 0;
    }

    /* Without a crystal that answers in time the core stays on its internal oscillator. */
    if (ready == 1) {
        /* The buses: AHB and APB2 at the core's clock, APB1 at half of it. */
        RCC->CFGR0 |= RCC_HPRE_DIV1;
        RCC->CFGR0 |= RCC_PPRE2_DIV1;
        RCC->CFGR0 |= RCC_PPRE1_DIV2;

        RCC->CFGR0 &= ~(RCC_PLLSRC | RCC_PLLXTPRE | RCC_PLLMULL);
        RCC->CFGR0 |= RCC_PLLSRC_HSE | RCC_PLLXTPRE_HSE | factor_bits;
        RCC->CTLR |= RCC_PLLON;
        while (!(RCC->CTLR & RCC_PLLRDY)) {
        }

        RCC->CFGR0 &= ~RCC_SW;
        RCC->CFGR0 |= RCC_SW_PLL;
        while ((RCC->CFGR0 & RCC_SWS) != ON_PLL) {
        }
    }

    /* The AHB divider field as a shift: undivided up to 7, then by 2 to 512 without 32. */
    uint8_t divider_shift[16] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 6, 7, 8, 9};
    uint32_t source = RCC->CFGR0 & RCC_SWS;
    uint32_t core;

    self->sws = source;
    if (source == ON_CRYSTAL) {
        core = crystal;
    } else if (source == ON_PLL) {
        factor = RCC->CFGR0 & RCC_PLLMULL;
        uint32_t from_crystal = RCC->CFGR0 & RCC_PLLSRC;

        self->pll_src = from_crystal;
        factor = (factor >> 18) + 2;
        if (factor == 17) { /* the field's last step */
            factor = 18;
        }
        self->pll_mult = factor;
        if (!from_crystal) {
            core = (EXTEN->EXTEN_CTR & EXTEN_PLL_HSI_PRE) ? HSI_VALUE * factor : (HSI_VALUE >> 1) * factor;
        } else {
            core = (RCC->CFGR0 & RCC_PLLXTPRE) ? (crystal >> 1) * factor : crystal * factor;
        }
    } else {
        core = HSI_VALUE;
    }

    uint32_t shift = divider_shift[(RCC->CFGR0 & RCC_HPRE) >> 4];

    self->ahb_shift = shift;
    self->hclk = core >> shift;
}
