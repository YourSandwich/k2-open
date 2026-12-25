/* RFID board reference: the MIFARE Classic card steps on top of the reader layer: find, authenticate, read a block
 * (0x080052dc-0x08005474, 0x08005990, 0x08005a48). GPLv3. */
#include "app.h"
#include "reader.h"

#define PICC_AUTHENT1A 0x60
#define PICC_READ 0x30
#define CMD_MF_AUTHENT 0x0E
#define Status2Reg 0x08
#define MF_CRYPTO1_ON 0x08
#define NO_SECTOR 0x40

uint8_t last_auth_sector = NO_SECTOR;
uint32_t crypto_on = 1;

uint8_t rfid_block_read(uint8_t *uid, uint8_t *key, uint8_t block, uint8_t *buf)
{
    uint8_t status;
    uint8_t sector;

    sector = block & 0xFC;
    if (sector != last_auth_sector) {
        status = rfid_card_auth(block, key, uid);
        if (status == 0) {
            last_auth_sector = sector;
        }
    }
    status = rfid_card_read(block, buf);
    if (status) {
        return 1;
    }
    return 0;
}

uint8_t rfid_card_auth(uint8_t block, uint8_t *key, uint8_t *uid)
{
    uint8_t reg_data;

    if (crypto_on) {
        SetReg(Status2Reg, 0x00);
    }
    crypto_on = 0;
    SetReg(TxModeReg, 0x80);
    SetReg(RxModeReg, 0x80);
    SetReg(CommandReg, CMD_IDLE);
    SetReg(FIFOLevelReg, 0x80);
    SetReg(FIFODataReg, PICC_AUTHENT1A);
    SetReg(FIFODataReg, block);
    SetReg(FIFODataReg, key[0]);
    SetReg(FIFODataReg, key[1]);
    SetReg(FIFODataReg, key[2]);
    SetReg(FIFODataReg, key[3]);
    SetReg(FIFODataReg, key[4]);
    SetReg(FIFODataReg, key[5]);
    SetReg(FIFODataReg, uid[0]);
    SetReg(FIFODataReg, uid[1]);
    SetReg(FIFODataReg, uid[2]);
    SetReg(FIFODataReg, uid[3]);
    SetReg(CommandReg, CMD_MF_AUTHENT);
    SetReg(BitFramingReg, 0x80);
    delay_ms(10);
    GetReg(Status2Reg, &reg_data);
    if (reg_data & MF_CRYPTO1_ON) {
        return 0;
    } else {
        printf("card auth block %d failed, reg_data = %x\n", block, reg_data);
    }
    return 1;
}

uint8_t rfid_card_read(uint8_t block, uint8_t *buf)
{
    uint8_t reg_data;
    uint8_t i;

    if (block >= 64) {
        printf("card_read: block num %d is error!\n", block);
        return 2;
    }
    SetReg(TxModeReg, 0x80);
    SetReg(RxModeReg, 0x80);
    SetReg(CommandReg, CMD_IDLE);
    SetReg(FIFOLevelReg, 0x80);
    SetReg(FIFODataReg, PICC_READ);
    SetReg(FIFODataReg, block);
    SetReg(CommandReg, CMD_TRANSCEIVE);
    SetReg(BitFramingReg, 0x80);
    delay_ms(10);
    GetReg(FIFOLevelReg, &reg_data);
    if (reg_data == 16) {
        for (i = 0; i < 16; i++) {
            GetReg(FIFODataReg, buf + i);
        }
        return 0;
    } else {
        printf("card_read: reg_data = %d\n", reg_data);
    }
    return 1;
}

uint8_t rfid_info_read(uint8_t mode, uint8_t tries)
{
    uint8_t status;
    uint8_t i;

    for (i = 0; i < tries; i++) {
        if (i > 0) {
            rfid_card_find();
        }
        status = rfid_init_info_read(mode);
        if (status == 0) {
            return 0;
        }
        delay_ms(20);
    }
    return 1;
}

uint8_t rfid_card_find(void)
{
    uint8_t status;
    uint8_t unused[8] __attribute__((unused)); /* stock's frame holds 8 bytes it never touches */

    softReset();
    reader_config_type_a();
    SetAntenna(3);
    status = ReaderA_CardActivate();
    if (status) {
        SetAntenna(0);
        return 1;
    }
    /* Both branches are empty in stock too. */
    if (picc_a.atqa[0] == 0x04 && picc_a.atqa[1] == 0x00) {
    } else {
    }
    last_auth_sector = NO_SECTOR;
    return 0;
}
