/* CFS Pro main board: the chip's own flash, 0x08014a88-0x08014c7b of cfs6_236. GPLv3. */
#include "bus.h"
#include "gd32f30x.h"

#define PAGE_SIZE 2048U
#define TEST_PAGE 0x0803F800

static void flash_flags_clear(void)
{
    fmc_flag_clear(FMC_FLAG_BANK0_END);
    fmc_flag_clear(FMC_FLAG_BANK0_WPERR);
    fmc_flag_clear(FMC_FLAG_BANK0_PGERR);
}

void flash_erase(uint32_t address, uint16_t pages)
{
    if (pages == 0 || address % PAGE_SIZE) {
        LOG_E("FLASH", "erase bad addr/page %x %u", address, pages);
        return;
    }
    fmc_unlock();
    flash_flags_clear();
    for (int16_t i = 0; i < pages; i++) {
        uint32_t page = address + i * PAGE_SIZE;
        fmc_state_enum state = fmc_page_erase(page);

        flash_flags_clear();
        if (state != FMC_READY) {
            LOG_E("FLASH", "erase fail @%x st=%d", page, state);
            break;
        }
    }
    fmc_lock();
}

void flash_write(uint32_t address, const uint32_t *words, uint32_t count)
{
    if (words == NULL || count == 0 || address % 4) {
        LOG_E("FLASH", "write bad args");
        return;
    }
    fmc_unlock();
    flash_flags_clear();
    for (uint32_t i = 0; i < count; i++) {
        uint32_t at = address + i * 4;
        fmc_state_enum state = fmc_word_program(at, words[i]);

        if (state != FMC_READY) {
            LOG_E("FLASH", "program fail @%x st=%d", at, state);
            flash_flags_clear();
            break;
        }
    }
    fmc_lock();
}

static int flash(int argc, char **argv)
{
    if (argc > 1) {
        if (strcmp(argv[1], "read") == 0) {
            log_printf(0, "flash addr:%x value:", TEST_PAGE);
            for (uint8_t i = 0; i < 8; i++)
                log_printf(0, "%d ", ((uint32_t *)TEST_PAGE)[i]);
            log_printf(0, "\r\n");
        } else if (strcmp(argv[1], "write") == 0) {
            uint32_t words[8];
            int value = atoi(argv[2]);

            for (uint8_t i = 0; i < 8; i++)
                words[i] = value + i;
            flash_write(TEST_PAGE, words, 8);
        } else if (strcmp(argv[1], "erase") == 0) {
            atoi(argv[2]);
            flash_erase(TEST_PAGE, 1);
        }
    } else {
        log_printf(0, "Usage: \n");
        log_printf(0, "flash <erase> \n");
        log_printf(0, "flash <write> <value>\n");
        log_printf(0, "flash <read> \n");
    }
    return 0;
}
CONSOLE_COMMAND(flash, "flash [erase/write/read] [value]");

uint32_t flash_read(uint32_t address)
{
    return *(uint32_t *)address;
}
