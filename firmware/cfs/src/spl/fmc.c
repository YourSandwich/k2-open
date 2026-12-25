/* CFS board reference: the flash controller's and option bytes' library calls the image holds (0x0802465c-0x08024cc9).
 * Bank 1 exists only on parts over 512 KB; cfs0's 512 KB part takes bank 0. Follows GigaDevice's GD32F30x firmware
 * library, Copyright (c) 2020, GigaDevice Semiconductor Inc. (BSD, firmware/LICENSE.gigadevice), as far as the image's
 * code allows. GPLv3. */
#include "cfs0.h"

void fmc_wscnt_set(uint32_t wscnt)
{
    FMC_WS = (FMC_WS & ~FMC_WS_WSCNT) | wscnt;
}

void fmc_unlock(void)
{
    if (0U != (FMC_CTL0 & FMC_CTL_LK)) {
        FMC_KEY0 = FMC_UNLOCK_KEY0;
        FMC_KEY0 = FMC_UNLOCK_KEY1;
    }
    if (FMC_BANK0_SIZE < FMC_SIZE && 0U != (FMC_CTL1 & FMC_CTL_LK)) {
        FMC_KEY1 = FMC_UNLOCK_KEY0;
        FMC_KEY1 = FMC_UNLOCK_KEY1;
    }
}

void fmc_bank0_unlock(void)
{
    if (0U != (FMC_CTL0 & FMC_CTL_LK)) {
        FMC_KEY0 = FMC_UNLOCK_KEY0;
        FMC_KEY0 = FMC_UNLOCK_KEY1;
    }
}

void fmc_bank1_unlock(void)
{
    if (0U != (FMC_CTL1 & FMC_CTL_LK)) {
        FMC_KEY1 = FMC_UNLOCK_KEY0;
        FMC_KEY1 = FMC_UNLOCK_KEY1;
    }
}

void fmc_lock(void)
{
    FMC_CTL0 |= FMC_CTL_LK;
    if (FMC_BANK0_SIZE < FMC_SIZE) {
        FMC_CTL1 |= FMC_CTL_LK;
    }
}

void fmc_bank0_lock(void)
{
    FMC_CTL0 |= FMC_CTL_LK;
}

void fmc_bank1_lock(void)
{
    FMC_CTL1 |= FMC_CTL_LK;
}

fmc_state_enum fmc_bank0_state_get(void)
{
    if (0U != (FMC_STAT0 & FMC_STAT_BUSY)) {
        return FMC_BUSY;
    }
    if (0U != (FMC_STAT0 & FMC_STAT_WPERR)) {
        return FMC_WPERR;
    }
    if (0U != (FMC_STAT0 & FMC_STAT_PGERR)) {
        return FMC_PGERR;
    }
    return FMC_READY;
}

fmc_state_enum fmc_bank0_ready_wait(uint32_t timeout)
{
    fmc_state_enum fmc_state;

    do {
        fmc_state = fmc_bank0_state_get();
        timeout--;
    } while (FMC_BUSY == fmc_state && 0U != timeout);
    return (FMC_BUSY == fmc_state) ? FMC_TOERR : fmc_state;
}

fmc_state_enum fmc_bank1_state_get(void)
{
    if (0U != (FMC_STAT1 & FMC_STAT_BUSY)) {
        return FMC_BUSY;
    }
    if (0U != (FMC_STAT1 & FMC_STAT_WPERR)) {
        return FMC_WPERR;
    }
    if (0U != (FMC_STAT1 & FMC_STAT_PGERR)) {
        return FMC_PGERR;
    }
    return FMC_READY;
}

fmc_state_enum fmc_bank1_ready_wait(uint32_t timeout)
{
    fmc_state_enum fmc_state;

    do {
        fmc_state = fmc_bank1_state_get();
        timeout--;
    } while (FMC_BUSY == fmc_state && 0U != timeout);
    return (FMC_BUSY == fmc_state) ? FMC_TOERR : fmc_state;
}

/* Stock sends the address 0x0807FFFF itself to bank 1 (`bcs` at 0x08024770), as in every bank choice below. */
static uint32_t fmc_on_bank1(uint32_t address)
{
    return (FMC_BANK0_SIZE < FMC_SIZE && FMC_BANK0_END_ADDRESS <= address) ? 1U : 0U;
}

fmc_state_enum fmc_page_erase(uint32_t page_address)
{
    fmc_state_enum fmc_state;

    if (0U != fmc_on_bank1(page_address)) {
        fmc_state = fmc_bank1_ready_wait(FMC_TIMEOUT_COUNT);
        if (FMC_READY == fmc_state) {
            FMC_CTL1 |= FMC_CTL_PER;
            FMC_ADDR1 = page_address;
            if (0U != (FMC_OBSTAT & FMC_OBSTAT_SPC)) {
                FMC_ADDR0 = page_address;
            }
            FMC_CTL1 |= FMC_CTL_START;
            fmc_state = fmc_bank1_ready_wait(FMC_TIMEOUT_COUNT);
            FMC_CTL1 &= ~FMC_CTL_PER;
        }
    } else {
        fmc_state = fmc_bank0_ready_wait(FMC_TIMEOUT_COUNT);
        if (FMC_READY == fmc_state) {
            FMC_CTL0 |= FMC_CTL_PER;
            FMC_ADDR0 = page_address;
            FMC_CTL0 |= FMC_CTL_START;
            fmc_state = fmc_bank0_ready_wait(FMC_TIMEOUT_COUNT);
            FMC_CTL0 &= ~FMC_CTL_PER;
        }
    }
    return fmc_state;
}

/* On two banks a failed bank 0 wait still erases bank 1; a failed bank 0 erase stops there. */
fmc_state_enum fmc_mass_erase(void)
{
    fmc_state_enum fmc_state;

    if (FMC_BANK0_SIZE < FMC_SIZE) {
        fmc_state = fmc_bank0_ready_wait(FMC_TIMEOUT_COUNT);
        if (FMC_READY == fmc_state) {
            FMC_CTL0 |= FMC_CTL_MER;
            FMC_CTL0 |= FMC_CTL_START;
            fmc_state = fmc_bank0_ready_wait(FMC_TIMEOUT_COUNT);
            if (FMC_READY != fmc_state) {
                return fmc_state;
            }
            FMC_CTL0 &= ~FMC_CTL_MER;
        }
        fmc_state = fmc_bank1_ready_wait(FMC_TIMEOUT_COUNT);
        if (FMC_READY == fmc_state) {
            FMC_CTL1 |= FMC_CTL_MER;
            FMC_CTL1 |= FMC_CTL_START;
            fmc_state = fmc_bank1_ready_wait(FMC_TIMEOUT_COUNT);
            FMC_CTL1 &= ~FMC_CTL_MER;
        }
    } else {
        fmc_state = fmc_bank0_ready_wait(FMC_TIMEOUT_COUNT);
        if (FMC_READY == fmc_state) {
            FMC_CTL0 |= FMC_CTL_MER;
            FMC_CTL0 |= FMC_CTL_START;
            fmc_state = fmc_bank0_ready_wait(FMC_TIMEOUT_COUNT);
            FMC_CTL0 &= ~FMC_CTL_MER;
        }
    }
    return fmc_state;
}

fmc_state_enum fmc_bank0_erase(void)
{
    fmc_state_enum fmc_state = fmc_bank0_ready_wait(FMC_TIMEOUT_COUNT);

    if (FMC_READY == fmc_state) {
        FMC_CTL0 |= FMC_CTL_MER;
        FMC_CTL0 |= FMC_CTL_START;
        fmc_state = fmc_bank0_ready_wait(FMC_TIMEOUT_COUNT);
        FMC_CTL0 &= ~FMC_CTL_MER;
    }
    return fmc_state;
}

fmc_state_enum fmc_bank1_erase(void)
{
    fmc_state_enum fmc_state = fmc_bank1_ready_wait(FMC_TIMEOUT_COUNT);

    if (FMC_READY == fmc_state) {
        FMC_CTL1 |= FMC_CTL_MER;
        FMC_CTL1 |= FMC_CTL_START;
        fmc_state = fmc_bank1_ready_wait(FMC_TIMEOUT_COUNT);
        FMC_CTL1 &= ~FMC_CTL_MER;
    }
    return fmc_state;
}

fmc_state_enum fmc_word_program(uint32_t address, uint32_t data)
{
    fmc_state_enum fmc_state;

    if (0U != fmc_on_bank1(address)) {
        fmc_state = fmc_bank1_ready_wait(FMC_TIMEOUT_COUNT);
        if (FMC_READY == fmc_state) {
            FMC_CTL1 |= FMC_CTL_PG;
            REG32(address) = data;
            fmc_state = fmc_bank1_ready_wait(FMC_TIMEOUT_COUNT);
            FMC_CTL1 &= ~FMC_CTL_PG;
        }
    } else {
        fmc_state = fmc_bank0_ready_wait(FMC_TIMEOUT_COUNT);
        if (FMC_READY == fmc_state) {
            FMC_CTL0 |= FMC_CTL_PG;
            REG32(address) = data;
            fmc_state = fmc_bank0_ready_wait(FMC_TIMEOUT_COUNT);
            FMC_CTL0 &= ~FMC_CTL_PG;
        }
    }
    return fmc_state;
}

fmc_state_enum fmc_halfword_program(uint32_t address, uint32_t data)
{
    fmc_state_enum fmc_state;

    if (0U != fmc_on_bank1(address)) {
        fmc_state = fmc_bank1_ready_wait(FMC_TIMEOUT_COUNT);
        if (FMC_READY == fmc_state) {
            FMC_CTL1 |= FMC_CTL_PG;
            REG16(address) = (uint16_t)data;
            fmc_state = fmc_bank1_ready_wait(FMC_TIMEOUT_COUNT);
            FMC_CTL1 &= ~FMC_CTL_PG;
        }
    } else {
        fmc_state = fmc_bank0_ready_wait(FMC_TIMEOUT_COUNT);
        if (FMC_READY == fmc_state) {
            FMC_CTL0 |= FMC_CTL_PG;
            REG16(address) = (uint16_t)data;
            fmc_state = fmc_bank0_ready_wait(FMC_TIMEOUT_COUNT);
            FMC_CTL0 &= ~FMC_CTL_PG;
        }
    }
    return fmc_state;
}

/* The bit-program enable is set after the wait whatever the wait returned (0x080249a2). */
fmc_state_enum fmc_word_reprogram(uint32_t address, uint32_t data)
{
    fmc_state_enum fmc_state;

    if (0U != fmc_on_bank1(address)) {
        fmc_state = fmc_bank1_ready_wait(FMC_TIMEOUT_COUNT);
        FMC_WSEN |= FMC_WSEN_BPEN;
        if (FMC_READY == fmc_state) {
            FMC_CTL1 |= FMC_CTL_PG;
            REG32(address) = data;
            fmc_state = fmc_bank1_ready_wait(FMC_TIMEOUT_COUNT);
            FMC_CTL1 &= ~FMC_CTL_PG;
        }
    } else {
        fmc_state = fmc_bank0_ready_wait(FMC_TIMEOUT_COUNT);
        FMC_WSEN |= FMC_WSEN_BPEN;
        if (FMC_READY == fmc_state) {
            FMC_CTL0 |= FMC_CTL_PG;
            REG32(address) = data;
            fmc_state = fmc_bank0_ready_wait(FMC_TIMEOUT_COUNT);
            FMC_CTL0 &= ~FMC_CTL_PG;
        }
    }
    return fmc_state;
}

void ob_unlock(void)
{
    if (0U == (FMC_CTL0 & FMC_CTL0_OBWEN)) {
        FMC_OBKEY = FMC_UNLOCK_KEY0;
        FMC_OBKEY = FMC_UNLOCK_KEY1;
    }
}

void ob_lock(void)
{
    FMC_CTL0 &= ~FMC_CTL0_OBWEN;
}

FlagStatus ob_spc_get(void)
{
    return (0U != (FMC_OBSTAT & FMC_OBSTAT_SPC)) ? SET : RESET;
}

/* A failed erase that is not a timeout clears OBPG and leaves OBER set, as stock does (notes/issues/cfs_firmware.md,
 * the option-byte erase CANDIDATE). */
fmc_state_enum ob_erase(void)
{
    uint32_t temp_spc = FMC_NSPC;
    fmc_state_enum fmc_state = fmc_bank0_ready_wait(FMC_TIMEOUT_COUNT);

    if (RESET != ob_spc_get()) {
        temp_spc = FMC_USPC;
    }
    if (FMC_READY == fmc_state) {
        FMC_CTL0 |= FMC_CTL0_OBER;
        FMC_CTL0 |= FMC_CTL_START;
        fmc_state = fmc_bank0_ready_wait(FMC_TIMEOUT_COUNT);
        if (FMC_READY == fmc_state) {
            FMC_CTL0 &= ~FMC_CTL0_OBER;
            FMC_CTL0 |= FMC_CTL0_OBPG;
            OB_SPC = (uint16_t)temp_spc;
            fmc_state = fmc_bank0_ready_wait(FMC_TIMEOUT_COUNT);
        }
        if (FMC_TOERR != fmc_state) {
            FMC_CTL0 &= ~FMC_CTL0_OBPG;
        }
    }
    return fmc_state;
}

/* Each byte of the inverted mask that is not 0xFF goes to its option halfword, stopping at the first failed wait. */
fmc_state_enum ob_write_protection_enable(uint32_t ob_wp)
{
    fmc_state_enum fmc_state = fmc_bank0_ready_wait(FMC_TIMEOUT_COUNT);
    uint32_t i, temp_wp;

    ob_wp = ~ob_wp;
    if (FMC_READY != fmc_state) {
        return fmc_state;
    }
    FMC_CTL0 |= FMC_CTL0_OBPG;
    for (i = 0U; i < 4U && FMC_READY == fmc_state; i++) {
        temp_wp = (ob_wp >> (8U * i)) & 0xFFU;
        if (0xFFU != temp_wp) {
            OB_WP(i) = (uint16_t)temp_wp;
            fmc_state = fmc_bank0_ready_wait(FMC_TIMEOUT_COUNT);
        }
    }
    if (FMC_TOERR != fmc_state) {
        FMC_CTL0 &= ~FMC_CTL0_OBPG;
    }
    return fmc_state;
}

fmc_state_enum ob_security_protection_config(uint32_t ob_spc)
{
    fmc_state_enum fmc_state = fmc_bank0_ready_wait(FMC_TIMEOUT_COUNT);

    if (FMC_READY != fmc_state) {
        return fmc_state;
    }
    FMC_CTL0 |= FMC_CTL0_OBER;
    FMC_CTL0 |= FMC_CTL_START;
    fmc_state = fmc_bank0_ready_wait(FMC_TIMEOUT_COUNT);
    if (FMC_READY == fmc_state) {
        FMC_CTL0 &= ~FMC_CTL0_OBER;
        FMC_CTL0 |= FMC_CTL0_OBPG;
        OB_SPC = (uint16_t)ob_spc;
        fmc_state = fmc_bank0_ready_wait(FMC_TIMEOUT_COUNT);
        if (FMC_TOERR != fmc_state) {
            FMC_CTL0 &= ~FMC_CTL0_OBPG;
        }
    } else if (FMC_TOERR != fmc_state) {
        FMC_CTL0 &= ~FMC_CTL0_OBER;
    }
    return fmc_state;
}

fmc_state_enum ob_user_write(uint32_t ob_fwdgt, uint32_t ob_deepsleep, uint32_t ob_stdby, uint32_t ob_boot)
{
    fmc_state_enum fmc_state = fmc_bank0_ready_wait(FMC_TIMEOUT_COUNT);

    if (FMC_READY != fmc_state) {
        return fmc_state;
    }
    FMC_CTL0 |= FMC_CTL0_OBPG;
    OB_USER = (uint16_t)(ob_boot | ob_fwdgt | ob_deepsleep | ob_stdby | OB_USER_MASK);
    fmc_state = fmc_bank0_ready_wait(FMC_TIMEOUT_COUNT);
    if (FMC_TOERR != fmc_state) {
        FMC_CTL0 &= ~FMC_CTL0_OBPG;
    }
    return fmc_state;
}

fmc_state_enum ob_data_program(uint32_t address, uint32_t data)
{
    fmc_state_enum fmc_state = fmc_bank0_ready_wait(FMC_TIMEOUT_COUNT);

    if (FMC_READY != fmc_state) {
        return fmc_state;
    }
    FMC_CTL0 |= FMC_CTL0_OBPG;
    REG16(address) = (uint16_t)data;
    fmc_state = fmc_bank0_ready_wait(FMC_TIMEOUT_COUNT);
    if (FMC_TOERR != fmc_state) {
        FMC_CTL0 &= ~FMC_CTL0_OBPG;
    }
    return fmc_state;
}

uint8_t ob_user_get(void)
{
    return (uint8_t)((FMC_OBSTAT & FMC_OBSTAT_USER) >> 2);
}

uint16_t ob_data_get(void)
{
    return (uint16_t)((FMC_OBSTAT & FMC_OBSTAT_DATA) >> 10);
}

uint32_t ob_write_protection_get(void)
{
    return FMC_WP;
}

void fmc_interrupt_enable(uint32_t interrupt)
{
    FMC_REG_VAL(interrupt) |= BIT(FMC_BIT_POS(interrupt));
}

void fmc_interrupt_disable(uint32_t interrupt)
{
    FMC_REG_VAL(interrupt) &= ~BIT(FMC_BIT_POS(interrupt));
}

FlagStatus fmc_flag_get(uint32_t flag)
{
    return (0U != (FMC_REG_VAL(flag) & BIT(FMC_BIT_POS(flag)))) ? SET : RESET;
}

void fmc_flag_clear(uint32_t flag)
{
    FMC_REG_VAL(flag) |= BIT(FMC_BIT_POS(flag));
}

/* Both tests are cut to 8 bits as stock's are (uxtb at 0x08024c96 and 0x08024c98), so a flag or enable bit above 7
 * never tests set (notes/issues/cfs_firmware.md, the FMC interrupt flag CANDIDATE). */
FlagStatus fmc_interrupt_flag_get(uint32_t flag)
{
    uint8_t ret1 = (uint8_t)(FMC_REG_VALS(flag) & BIT(FMC_BIT_POS0(flag)));
    uint8_t ret2;

    if (FMC_STAT0_REG_OFFSET == (flag >> 12)) {
        ret2 = (uint8_t)(FMC_CTL0 & BIT(FMC_BIT_POS1(flag)));
    } else {
        ret2 = (uint8_t)(FMC_CTL1 & BIT(FMC_BIT_POS1(flag)));
    }
    return (0U != ret1 && 0U != ret2) ? SET : RESET;
}

void fmc_interrupt_flag_clear(uint32_t flag)
{
    FMC_REG_VALS(flag) |= BIT(FMC_BIT_POS0(flag));
}
