/* RFID board reference: SysTick busy-wait delays scaled by float factors set at start (0x08004724, 0x08004798,
 * 0x080067f0). GPLv3. */
#include "app.h"
#include "rfd0.h"

float fac_ms;
float fac_us;

void delay_ms(uint32_t nms)
{
    uint32_t temp;

    SysTick->LOAD = (uint32_t)(nms * fac_ms);
    SysTick->VAL = 0x00;
    SysTick->CTRL = 0x01;
    do {
        temp = SysTick->CTRL;
    } while ((temp & 0x01) && !(temp & (1 << 16)));
    SysTick->CTRL &= ~0x01;
    SysTick->VAL = 0x00;
}

void delay_us(uint32_t nus)
{
    uint32_t temp;

    SysTick->LOAD = (uint32_t)(nus * fac_us);
    SysTick->VAL = 0x00;
    SysTick->CTRL = 0x01;
    do {
        temp = SysTick->CTRL;
    } while ((temp & 0x01) && !(temp & (1 << 16)));
    SysTick->CTRL &= ~0x01;
    SysTick->VAL = 0x00;
}

void systick_config(void)
{
    fac_us = SystemCoreClock / 8000000.0f;
    fac_ms = fac_us * 1000.0f;
    if (SysTick_Config(SystemCoreClock / 1000U)) {
        while (1) {
        }
    }
    __NVIC_SetPriority(SysTick_IRQn, 0x00U);
}

uint32_t delay_count;

void delay_tick(void)
{
    if (delay_count) {
        delay_count--;
    }
}
