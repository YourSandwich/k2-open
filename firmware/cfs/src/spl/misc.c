/* CFS board reference: the NVIC, SCB and SysTick library calls the image holds (0x08023954-0x08023a41). Follows
 * GigaDevice's GD32F30x firmware library, Copyright (c) 2020, GigaDevice Semiconductor Inc. (BSD,
 * firmware/LICENSE.gigadevice), as far as the image's code allows. GPLv3. */
#include "cfs0.h"

void nvic_priority_group_set(uint32_t nvic_prigroup)
{
    SCB_AIRCR = NVIC_AIRCR_VECTKEY | nvic_prigroup;
}

/* The priority group in AIRCR bits 8-10 splits the IRQ's 4 priority bits into pre-emption and sub priority; a group
 * outside 3-7 is first set to 5 (2 + 2 bits). Each test reads AIRCR again, as stock's chain does. */
void nvic_irq_enable(uint32_t nvic_irq, uint32_t nvic_irq_pre_priority, uint32_t nvic_irq_sub_priority)
{
    uint32_t temp_pre, temp_sub, temp_priority;

    if (((SCB_AIRCR & 0x700U) >> 8) == 7U) {
        temp_pre = 0U;
        temp_sub = 4U;
    } else if (((SCB_AIRCR & 0x700U) >> 8) == 6U) {
        temp_pre = 1U;
        temp_sub = 3U;
    } else if (((SCB_AIRCR & 0x700U) >> 8) == 5U) {
        temp_pre = 2U;
        temp_sub = 2U;
    } else if (((SCB_AIRCR & 0x700U) >> 8) == 4U) {
        temp_pre = 3U;
        temp_sub = 1U;
    } else if (((SCB_AIRCR & 0x700U) >> 8) == 3U) {
        temp_pre = 4U;
        temp_sub = 0U;
    } else {
        nvic_priority_group_set(0x500U);
        temp_pre = 2U;
        temp_sub = 2U;
    }
    temp_priority = nvic_irq_pre_priority << (4U - temp_pre);
    temp_priority |= nvic_irq_sub_priority & (0x0FU >> (4U - temp_sub));
    REG8(NVIC_IP_BASE + nvic_irq) = (uint8_t)(temp_priority << 4);
    REG32(NVIC_ISER_BASE + ((nvic_irq >> 5) << 2)) = BIT(nvic_irq & 0x1FU);
}

void nvic_irq_disable(uint32_t nvic_irq)
{
    REG32(NVIC_ICER_BASE + ((nvic_irq >> 5) << 2)) = BIT(nvic_irq & 0x1FU);
}

void nvic_vector_table_set(uint32_t nvic_vict_tab, uint32_t offset)
{
    SCB_VTOR = nvic_vict_tab | (offset & NVIC_VECTTAB_OFFSET_MASK);
}

void system_lowpower_set(uint32_t lowpower_mode)
{
    SCB_SCR |= lowpower_mode;
}

void system_lowpower_reset(uint32_t lowpower_mode)
{
    SCB_SCR &= ~lowpower_mode;
}

void systick_clksource_set(uint32_t systick_clksource)
{
    if (SYSTICK_CLKSOURCE_HCLK == systick_clksource) {
        SYSTICK_CTRL |= SYSTICK_CLKSOURCE_HCLK;
    } else {
        SYSTICK_CTRL &= ~SYSTICK_CLKSOURCE_HCLK;
    }
}
