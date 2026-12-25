/* RFID board (rfd0_010) reference: the tag reader chip on the soft I2C bus (7-bit address 0x28) and the type A card
 * record. Register names and command codes as in NXP's MFRC522 data sheet, Rev. 3.9, 9.2 and 10.3; *I:* the board's
 * reader keeps that map (the image only shows the numbers). GPLv3. */
#ifndef READER_H
#define READER_H

#include <stdint.h>

#define RFID_ADDR 0x50

#define CommandReg 0x01
#define FIFODataReg 0x09
#define FIFOLevelReg 0x0A
#define ControlReg 0x0C
#define BitFramingReg 0x0D
#define TxModeReg 0x12
#define RxModeReg 0x13
#define TxControlReg 0x14
#define TxASKReg 0x15
#define RxThresholdReg 0x18
#define ModWidthReg 0x24
#define RFCfgReg 0x26
#define GsNReg 0x27
#define CWGsPReg 0x28

#define CMD_IDLE 0x00
#define CMD_TRANSCEIVE 0x0C
#define CMD_SOFT_RESET 0x0F

#define PICC_WUPA 0x52
#define PICC_CASCADE1 0x93
#define PICC_CASCADE2 0x95

#define READER_ERROR 0xF4

/* What the type A steps read from the card: ATQA, the UID of cascade levels 1 and 2, their BCC, the SAK. */
typedef struct {
    uint8_t atqa[2];
    uint8_t uid[8];
    uint8_t bcc;
    uint8_t sak;
} picc_a_t;

extern picc_a_t picc_a;

uint8_t GetReg(uint8_t reg_addr, uint8_t *reg_data);
uint8_t SetReg(uint8_t reg_addr, uint8_t reg_data);
void ModifyReg(uint8_t reg_addr, uint8_t mask, uint8_t set);
void SetAntenna(uint8_t mode);
uint8_t ReaderA_Wakeup(void);
uint8_t ReaderA_AntiColl1(void);
uint8_t ReaderA_AntiColl2(void);
uint8_t ReaderA_Select1(void);
uint8_t ReaderA_Select2(void);
uint8_t ReaderA_CardActivate(void);
uint8_t softReset(void);
void reader_config_type_a(void);

#endif
