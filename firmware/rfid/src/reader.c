/* RFID board reference: the reader's register access and the type A card steps (0x08003894-0x08003f28,
 * 0x08005a00, 0x08005bd4). A failed I2C byte leaves the bus without a STOP, as in stock. GPLv3. */
#include "app.h"
#include "reader.h"

picc_a_t picc_a;

uint8_t GetReg(uint8_t reg_addr, uint8_t *reg_data)
{
    uint8_t ack;

    i2c_start();
    i2c_write_byte(RFID_ADDR, &ack);
    if (ack) {
        printf("GetReg: send RFID_ADDR failed!\n");
        return 1;
    }
    i2c_write_byte(reg_addr & 0x3F, &ack);
    if (ack) {
        printf("GetReg: send reg_addr failed!\n");
        return 2;
    }
    i2c_stop();
    i2c_start();
    i2c_write_byte(RFID_ADDR | 1, &ack);
    if (ack) {
        printf("GetReg:  RFID_ADDR read failed!\n");
        return 3;
    }
    i2c_read_byte(reg_data, 1);
    i2c_stop();
    return 0;
}

void ModifyReg(uint8_t reg_addr, uint8_t mask, uint8_t set)
{
    uint8_t reg_data;

    GetReg(reg_addr, &reg_data);
    if (set) {
        reg_data |= mask;
    } else {
        reg_data &= ~mask;
    }
    SetReg(reg_addr, reg_data);
}

uint8_t ReaderA_AntiColl1(void)
{
    uint8_t reg_data;

    SetReg(TxModeReg, 0x00);
    SetReg(RxModeReg, 0x00);
    SetReg(CommandReg, CMD_IDLE);
    SetReg(FIFOLevelReg, 0x80);
    SetReg(FIFODataReg, PICC_CASCADE1);
    SetReg(FIFODataReg, 0x20);
    SetReg(CommandReg, CMD_TRANSCEIVE);
    SetReg(BitFramingReg, 0x80);
    delay_ms(2);
    GetReg(FIFOLevelReg, &reg_data);
    if (reg_data == 5) {
        GetReg(FIFODataReg, &picc_a.uid[0]);
        GetReg(FIFODataReg, &picc_a.uid[1]);
        GetReg(FIFODataReg, &picc_a.uid[2]);
        GetReg(FIFODataReg, &picc_a.uid[3]);
        GetReg(FIFODataReg, &picc_a.bcc);
        if ((picc_a.uid[0] ^ picc_a.uid[1] ^ picc_a.uid[2] ^ picc_a.uid[3]) == picc_a.bcc) {
            return 0;
        }
    }
    return READER_ERROR;
}

uint8_t ReaderA_AntiColl2(void)
{
    uint8_t reg_data;

    SetReg(TxModeReg, 0x00);
    SetReg(RxModeReg, 0x00);
    SetReg(CommandReg, CMD_IDLE);
    SetReg(FIFOLevelReg, 0x80);
    SetReg(FIFODataReg, PICC_CASCADE2);
    SetReg(FIFODataReg, 0x20);
    SetReg(CommandReg, CMD_TRANSCEIVE);
    SetReg(BitFramingReg, 0x80);
    delay_ms(2);
    GetReg(FIFOLevelReg, &reg_data);
    if (reg_data == 5) {
        GetReg(FIFODataReg, &picc_a.uid[4]);
        GetReg(FIFODataReg, &picc_a.uid[5]);
        GetReg(FIFODataReg, &picc_a.uid[6]);
        GetReg(FIFODataReg, &picc_a.uid[7]);
        GetReg(FIFODataReg, &picc_a.bcc);
        if ((picc_a.uid[4] ^ picc_a.uid[5] ^ picc_a.uid[6] ^ picc_a.uid[7]) == picc_a.bcc) {
            return 0;
        }
    }
    return READER_ERROR;
}

uint8_t ReaderA_CardActivate(void)
{
    uint8_t result;

    result = ReaderA_Wakeup();
    if (result) {
        return 1;
    }
    result = ReaderA_AntiColl1();
    if (result) {
        return 2;
    }
    if (picc_a.atqa[0] == 0x04 && picc_a.atqa[1] == 0x00) {
        result = ReaderA_Select1();
        if (result) {
            return 3;
        }
    } else {
        result = ReaderA_Select1();
        if (result) {
            return 3;
        }
        result = ReaderA_AntiColl2();
        if (result) {
            return 2;
        }
        result = ReaderA_Select2();
        if (result) {
            return 3;
        }
    }
    return 0;
}

uint8_t ReaderA_Select1(void)
{
    uint8_t reg_data;

    SetReg(TxModeReg, 0x80);
    SetReg(RxModeReg, 0x80);
    SetReg(CommandReg, CMD_IDLE);
    SetReg(FIFOLevelReg, 0x80);
    SetReg(FIFODataReg, PICC_CASCADE1);
    SetReg(FIFODataReg, 0x70);
    SetReg(FIFODataReg, picc_a.uid[0]);
    SetReg(FIFODataReg, picc_a.uid[1]);
    SetReg(FIFODataReg, picc_a.uid[2]);
    SetReg(FIFODataReg, picc_a.uid[3]);
    SetReg(FIFODataReg, picc_a.bcc);
    SetReg(CommandReg, CMD_TRANSCEIVE);
    SetReg(BitFramingReg, 0x80);
    delay_ms(2);
    GetReg(FIFOLevelReg, &reg_data);
    if (reg_data == 1) {
        GetReg(FIFODataReg, &picc_a.sak);
        return 0;
    } else {
        printf("ReaderA_Select: reg_data = %x\n", reg_data);
    }
    return READER_ERROR;
}

uint8_t ReaderA_Select2(void)
{
    uint8_t reg_data;

    SetReg(TxModeReg, 0x80);
    SetReg(RxModeReg, 0x80);
    SetReg(CommandReg, CMD_IDLE);
    SetReg(FIFOLevelReg, 0x80);
    SetReg(FIFODataReg, PICC_CASCADE2);
    SetReg(FIFODataReg, 0x70);
    SetReg(FIFODataReg, picc_a.uid[4]);
    SetReg(FIFODataReg, picc_a.uid[5]);
    SetReg(FIFODataReg, picc_a.uid[6]);
    SetReg(FIFODataReg, picc_a.uid[7]);
    SetReg(FIFODataReg, picc_a.bcc);
    SetReg(CommandReg, CMD_TRANSCEIVE);
    SetReg(BitFramingReg, 0x80);
    delay_ms(2);
    GetReg(FIFOLevelReg, &reg_data);
    if (reg_data == 1) {
        GetReg(FIFODataReg, &picc_a.sak);
        return 0;
    } else {
        printf("ReaderA_Select: reg_data = %x\n", reg_data);
    }
    return READER_ERROR;
}

uint8_t ReaderA_Wakeup(void)
{
    uint8_t reg_data;

    SetReg(TxModeReg, 0x00);
    SetReg(RxModeReg, 0x00);
    SetReg(CommandReg, CMD_IDLE);
    SetReg(FIFOLevelReg, 0x80);
    SetReg(FIFODataReg, PICC_WUPA);
    SetReg(CommandReg, CMD_TRANSCEIVE);
    SetReg(BitFramingReg, 0x87);
    delay_ms(1);
    GetReg(FIFOLevelReg, &reg_data);
    if (reg_data == 2) {
        GetReg(FIFODataReg, &picc_a.atqa[0]);
        GetReg(FIFODataReg, &picc_a.atqa[1]);
        return 0;
    } else {
    }
    return 1;
}

void SetAntenna(uint8_t mode)
{
    if (mode == 0) {
        ModifyReg(TxControlReg, 0x03, 0);
    }
    if (mode == 1) {
        ModifyReg(TxControlReg, 0x01, 1);
        ModifyReg(TxControlReg, 0x02, 0);
    }
    if (mode == 2) {
        ModifyReg(TxControlReg, 0x01, 0);
        ModifyReg(TxControlReg, 0x02, 1);
    }
    if (mode == 3) {
        ModifyReg(TxControlReg, 0x03, 1);
    }
    delay_ms(10);
}

uint8_t SetReg(uint8_t reg_addr, uint8_t reg_data)
{
    uint8_t ack;

    i2c_start();
    i2c_write_byte(RFID_ADDR, &ack);
    if (ack) {
        printf("SetReg: send RFID_ADDR failed!\n");
        return 1;
    }
    i2c_write_byte(reg_addr & 0x3F, &ack);
    if (ack) {
        printf("SetReg: send reg_addr failed!\n");
        return 2;
    }
    i2c_write_byte(reg_data, &ack);
    if (ack) {
        printf("SetReg: send data failed!\n");
        return 3;
    }
    i2c_stop();
    return 0;
}

void reader_config_type_a(void)
{
    SetReg(ModWidthReg, 0x26);
    ModifyReg(TxASKReg, 0x40, 1);
    SetReg(GsNReg, 0xF0);
    SetReg(CWGsPReg, 0x1F);
    SetReg(ControlReg, 0x10);
    SetReg(RFCfgReg, 0x40);
    SetReg(RxThresholdReg, 0x54);
}

uint8_t softReset(void)
{
    uint8_t reg_data;

    SetReg(CommandReg, CMD_SOFT_RESET);
    delay_ms(1);
    GetReg(CommandReg, &reg_data);
    if (reg_data == 0x20) {
        return 0;
    }
    printf("softReset failed, reg_data = %x!\n", reg_data);
    return 1;
}
