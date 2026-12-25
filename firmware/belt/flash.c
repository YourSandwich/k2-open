/* bet0_000_001's calibration page access (stock 0x29b4-0x2a86): a fast-mode erase and word program of at most 64
 * bytes, and the read back. Names are ours: stock is stripped. GPLv3. */
#include "flash.h"

volatile FLASH_Status FLASHStatus = FLASH_COMPLETE;
volatile uint32_t WRPR_Value = 0xFFFFFFFF;
volatile uint32_t Flash_Addr;

uint8_t Flash_Write(uint32_t addr, uint8_t *buf, uint8_t len)
{
    uint32_t word = 0;
    uint8_t i;

    if (len > 64)
        return 0;
    FLASH_Unlock_Fast();
    WRPR_Value = FLASH_GetWriteProtectionOptionByte();
    if ((WRPR_Value & 0x8000) == 0) {
        FLASH_Lock_Fast();
        return 1;
    }
    FLASH_ClearFlag(FLASH_FLAG_BSY | FLASH_FLAG_EOP | FLASH_FLAG_WRPRTERR);
    Flash_Addr = addr;
    FLASH_ErasePage_Fast(Flash_Addr);
    while (len) {
        for (i = 0; i < 4; i++) {
            word >>= 8;
            if (len) {
                word |= (uint32_t)*buf << 24;
                buf++;
                len--;
            }
        }
        FLASHStatus = FLASH_ProgramWord(Flash_Addr, word);
        Flash_Addr += 4;
    }
    FLASH_Lock_Fast();
    return 1;
}

void Flash_Read(uint32_t addr, uint8_t *buf, uint8_t len)
{
    uint32_t word;
    uint8_t i;

    Flash_Addr = addr;
    while (len) {
        word = *(uint32_t *)Flash_Addr;
        for (i = 0; i < 4; i++) {
            if (len) {
                len--;
                *buf = word;
                buf++;
                word >>= 8;
            }
        }
        Flash_Addr += 4;
    }
}
