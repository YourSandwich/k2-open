/* RFID board reference: the free watchdog's driver calls the image makes (0x08004844-0x0800492c). Follows GigaDevice's
 * GD32E23x firmware library, Copyright (c) 2020, GigaDevice Semiconductor Inc. (BSD, firmware/LICENSE.gigadevice), as
 * far as the image's code allows. GPLv3. */
#include "rfd0.h"

/* Unlocks the registers, waits (bounded) for each update flag to clear, sets prescaler and reload, reloads. */
ErrStatus fwdgt_config(uint16_t reload_value, uint8_t prescaler_div)
{
    uint32_t timeout = FWDGT_TIMEOUT;
    uint32_t flag_status = RESET;

    FWDGT_CTL = 0x5555U;
    do {
        flag_status = FWDGT_STAT & BIT(0);
    } while ((--timeout > 0U) && ((uint32_t)RESET != flag_status));
    if ((uint32_t)RESET != flag_status) {
        return ERROR;
    }
    FWDGT_PSC = (uint32_t)prescaler_div;
    timeout = FWDGT_TIMEOUT;
    do {
        flag_status = FWDGT_STAT & BIT(1);
    } while ((--timeout > 0U) && ((uint32_t)RESET != flag_status));
    if ((uint32_t)RESET != flag_status) {
        return ERROR;
    }
    FWDGT_RLD = (uint32_t)reload_value & 0xFFFU;
    FWDGT_CTL = 0xAAAAU;
    return SUCCESS;
}

void fwdgt_counter_reload(void)
{
    FWDGT_CTL = 0xAAAAU;
}

void fwdgt_enable(void)
{
    FWDGT_CTL = 0xCCCCU;
}
