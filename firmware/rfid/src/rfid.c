/* RFID board reference: the tag poll loop and the record print (0x080063d8, 0x080064a8). GPLv3. */
#include "app.h"
#include "rfd0.h"
#include "reader.h"


rfid_store_t rfid_store;
uint8_t rfid_info_valid;
uint8_t rfid_poll_state;

uint8_t rfid_init_info_read(uint8_t mode)
{
    uint8_t status;
    uint8_t data[32];
    uint8_t plain[16];
    uint8_t key[6];
    uint8_t lo;
    uint8_t hi;
    uint8_t *text;
    uint8_t i;

    printf("rfid_init_info_read\n");
    memset(&rfid_store, 0, sizeof(rfid_store));
    if (picc_a.atqa[0] != 0x04 || picc_a.atqa[1] != 0x00) {
        status = rfid_card_read(4, data);
        if (status) {
            printf("read vector 4 is failed!\n");
            return 1;
        }
        status = rfid_card_read(8, data + 16);
        if (status) {
            printf("read vector 8 is failed!\n");
            return 1;
        }
        text = rfid_store.raw;
        for (i = 0; i < 20; i++) {
            lo = data[i];
            hi = lo >> 4;
            lo &= 0x0F;
            text[i * 2] = hi >= 10 ? hi + 55 : hi + 48;
            text[i * 2 + 1] = lo >= 10 ? lo + 55 : lo + 48;
        }
        return 0;
    } else {
        if (mode) {
            rfid_derive_key(picc_a.uid, key);
        } else {
            memset(key, 0xFF, 6);
        }
        status = rfid_block_read(picc_a.uid, key, 4, data);
        if (status) {
            return 1;
        }
        if (mode) {
            rfid_block_decrypt(data, plain);
            memcpy(data, plain, 16);
        }
        rfid_store.raw[0] = data[0];
        rfid_store.raw[1] = data[1];
        rfid_store.raw[2] = data[2];
        rfid_store.raw[3] = data[3];
        rfid_store.raw[4] = data[4];
        rfid_store.raw[5] = data[5];
        rfid_store.raw[6] = data[6];
        rfid_store.raw[7] = data[7];
        rfid_store.raw[8] = data[8];
        rfid_store.raw[9] = data[9];
        rfid_store.raw[10] = data[10];
        rfid_store.raw[11] = '1';
        rfid_store.raw[12] = data[12];
        rfid_store.raw[13] = data[13];
        rfid_store.raw[14] = data[14];
        rfid_store.raw[15] = data[15];
        status = rfid_block_read(picc_a.uid, key, 5, data);
        if (status) {
            return 1;
        }
        if (mode) {
            rfid_block_decrypt(data, plain);
            memcpy(data, plain, 16);
        }
        rfid_store.raw[16] = data[0];
        rfid_store.raw[17] = '0';
        rfid_store.raw[18] = data[2];
        rfid_store.raw[19] = data[3];
        rfid_store.raw[20] = data[4];
        rfid_store.raw[21] = data[5];
        rfid_store.raw[22] = data[6];
        rfid_store.raw[23] = data[7];
        rfid_store.raw[24] = data[8];
        rfid_store.raw[25] = data[9];
        rfid_store.raw[26] = data[10];
        rfid_store.raw[27] = data[11];
        rfid_store.raw[28] = data[12];
        rfid_store.raw[29] = data[13];
        rfid_store.raw[30] = data[14];
        rfid_store.raw[31] = data[15];
        status = rfid_block_read(picc_a.uid, key, 6, data);
        if (status) {
            return 1;
        }
        if (mode) {
            rfid_block_decrypt(data, plain);
            memcpy(data, plain, 16);
        }
        rfid_store.raw[32] = data[0];
        rfid_store.raw[33] = data[1];
        rfid_store.raw[34] = data[2];
        rfid_store.raw[35] = data[3];
        rfid_store.raw[36] = data[4];
        rfid_store.raw[37] = data[5];
        rfid_store.raw[38] = data[6];
        rfid_store.raw[39] = data[7];
        return 0;
    }
}

void rfid_info_print(void)
{
    char *name[10] = {"year", "month", "day", "supplier", "batch", "mat id", "color", "len", "number", "reserve"};
    uint8_t *data[10] = {
        (uint8_t *)&rfid_store.info.year, &rfid_store.info.month, (uint8_t *)&rfid_store.info.day, (uint8_t *)&rfid_store.info.supplier,
        (uint8_t *)&rfid_store.info.batch, rfid_store.info.mat_id, rfid_store.info.color, (uint8_t *)&rfid_store.info.len,
        rfid_store.info.number, rfid_store.info.reserve,
    };
    uint8_t len[10] = {2, 1, 2, 4, 2, 6, 7, 4, 6, 6};
    uint8_t i;
    uint8_t j;

    printf("------------base info-------------\n");
    for (i = 0; i < 10; i++) {
        printf("%s is ", name[i]);
        for (j = 0; j < len[i]; j++) {
            printf("%c", data[i][j]);
        }
        printf("\n");
    }
}

void rfid_poll(void)
{
    uint8_t status;
    uint8_t i;

    switch (rfid_poll_state) {
    case 0:
        status = rfid_card_find();
        if (status == 0) {
            delay_ms(50);
            status = rfid_card_find();
            if (status == 0) {
                rfid_poll_state = 2;
            }
        } else {
            delay_ms(100);
        }
        break;
    case 1:
        status = rfid_info_read(0, 2);
        if (status == 0) {
            printf("rfid info read success!\n");
            rfid_info_valid = 1;
            rfid_info_print();
            led_on();
            rfid_poll_state = 3;
        } else {
            rfid_info_valid = 0;
        }
        break;
    case 2:
        rfid_card_find();
        status = rfid_info_read(1, 2);
        if (status == 0) {
            printf("rfid info read success!\n");
            rfid_info_valid = 1;
            rfid_info_print();
            led_on();
            rfid_poll_state = 3;
        } else {
            rfid_info_valid = 0;
            printf("rfid info read fail!\n");
            rfid_poll_state = 0;
        }
        break;
    case 3:
        status = rfid_card_find();
        if (status != 0) {
            delay_ms(100);
            status = rfid_card_find();
            if (status != 0) {
                for (i = 0; i < 20; i++) {
                    delay_ms(100);
                    wdg_feed();
                }
                rfid_poll_state = 0;
                break;
            }
        } else {
            delay_ms(100);
        }
        break;
    default:
        break;
    }
}
