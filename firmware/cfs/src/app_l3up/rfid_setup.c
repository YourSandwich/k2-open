/* cfs0 app: the RFID readers' start-up: each reader's checked reset, up to three tries, a failure marked in
 * g_init_flags, and a reader's register set-up as stock writes it, ahead of rfid_card_activate's card select. */
#include "app_l3up.h"

#define RFID_READERS 2
#define RFID_RESET_TRIES 3
#define RFID_REG_TX_MODE 0x12
#define RFID_REG_RX_MODE 0x13

void rfid_readers_reset(void)
{
    for (uint8_t reader = 0; reader < RFID_READERS; reader++) {
        uint8_t tries = 0;

        while (rfid_reset_checked(reader)) {
            tries++;
            g_init_flags.rfid[reader] = 1;
            if (tries >= RFID_RESET_TRIES)
                break;
        }
    }
}

int rfid_reader_setup(uint8_t reader)
{
    rfid_reg_or(reader, 0x0c, 0x10);
    rfid_reg_or(reader, 0x15, 0x40);
    rfid_reg_set(reader, RFID_REG_TX_MODE, 0);
    rfid_reg_set(reader, RFID_REG_RX_MODE, 0);
    rfid_reg_set(reader, 0x27, 0xf1);
    rfid_reg_set(reader, 0x28, 0x3f);
    rfid_reg_set(reader, 0x29, 0x01);
    rfid_reg_set(reader, 0x26, 0x58);
    rfid_reg_set(reader, 0x18, 0x84);
    return rfid_reg_set(reader, 0x36, 0x40);
}
