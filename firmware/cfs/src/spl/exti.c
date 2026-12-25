/* CFS board reference: the EXTI's library calls the image holds (0x080235f4-0x080236ef). Follows GigaDevice's GD32F30x
 * firmware library, Copyright (c) 2020, GigaDevice Semiconductor Inc. (BSD, firmware/LICENSE.gigadevice), as far as the
 * image's code allows. GPLv3. */
#include "cfs0.h"

void exti_deinit(void)
{
    EXTI_INTEN = 0U;
    EXTI_EVEN = 0U;
    EXTI_RTEN = 0U;
    EXTI_FTEN = 0U;
    EXTI_SWIEV = 0U;
}

void exti_init(uint32_t linex, uint32_t mode, uint32_t trig_type)
{
    EXTI_INTEN &= ~linex;
    EXTI_EVEN &= ~linex;
    EXTI_RTEN &= ~linex;
    EXTI_FTEN &= ~linex;
    switch (mode) {
    case EXTI_INTERRUPT:
        EXTI_INTEN |= linex;
        break;
    case EXTI_EVENT:
        EXTI_EVEN |= linex;
        break;
    default:
        break;
    }
    switch (trig_type) {
    case EXTI_TRIG_RISING:
        EXTI_RTEN |= linex;
        EXTI_FTEN &= ~linex;
        break;
    case EXTI_TRIG_FALLING:
        EXTI_RTEN &= ~linex;
        EXTI_FTEN |= linex;
        break;
    case EXTI_TRIG_BOTH:
        EXTI_RTEN |= linex;
        EXTI_FTEN |= linex;
        break;
    default:
        break;
    }
}

void exti_interrupt_enable(uint32_t linex)
{
    EXTI_INTEN |= linex;
}

void exti_event_enable(uint32_t linex)
{
    EXTI_EVEN |= linex;
}

void exti_interrupt_disable(uint32_t linex)
{
    EXTI_INTEN &= ~linex;
}

void exti_event_disable(uint32_t linex)
{
    EXTI_EVEN &= ~linex;
}

FlagStatus exti_flag_get(uint32_t linex)
{
    return (0U != (EXTI_PD & linex)) ? SET : RESET;
}

void exti_flag_clear(uint32_t linex)
{
    EXTI_PD = linex;
}

FlagStatus exti_interrupt_flag_get(uint32_t linex)
{
    uint32_t flag_left = EXTI_PD & linex;
    uint32_t flag_right = EXTI_INTEN & linex;

    return (0U != flag_left && 0U != flag_right) ? SET : RESET;
}

void exti_interrupt_flag_clear(uint32_t linex)
{
    EXTI_PD = linex;
}

void exti_software_interrupt_enable(uint32_t linex)
{
    EXTI_SWIEV |= linex;
}

void exti_software_interrupt_disable(uint32_t linex)
{
    EXTI_SWIEV &= ~linex;
}
