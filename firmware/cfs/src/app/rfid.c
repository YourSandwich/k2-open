/* cfs0 app: the RFID records, 16 bytes per reader and antenna at 0x20004410, and the table main sets up beside them. */
#include "app.h"

uint8_t rfid_record_unready(uint8_t reader, uint8_t antenna)
{
    const uint8_t *rec = g_rfid_rec[reader][antenna];

    if (rec[0] == 4 && rec[1] == 0 && rec[14] == 8)
        return 0;
    return 1;
}

uint8_t table_200001ec_init(void)
{
    for (uint8_t i = 0; i < 4; i++)
        g_table_200001ec[i] = 0xff;
    return 0;
}

void float_from_bytes(const uint8_t *src, float *out)
{
    for (int i = 0; i < 4; i++)
        g_conv32.b[i] = src[i];
    *out = g_conv32.f;
}

void u16_to_bytes(uint8_t *dst, uint16_t value)
{
    g_conv16.h = value;
    for (int i = 0; i < 2; i++)
        dst[i] = g_conv16.b[i];
}

void u16_from_bytes(const uint8_t *src, uint16_t *out)
{
    for (int i = 0; i < 2; i++)
        g_conv16.b[i] = src[i];
    *out = g_conv16.h;
}

uint8_t rfid_readers_init(void)
{
    g_rfid_readers[0].reader = 40;
    g_rfid_readers[1].reader = 40;
    g_rfid_readers[2].reader = 41;
    g_rfid_readers[3].reader = 41;
    g_rfid_readers[0].index = 0;
    g_rfid_readers[1].index = 1;
    g_rfid_readers[2].index = 2;
    g_rfid_readers[3].index = 3;
    return 0;
}
