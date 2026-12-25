/* call_diff's masked-load fixture: C for stock's rfid_block_key 0x08026156, word 1 of each 12-byte record of the key
 * object at 0x0802bd59 into a 16-byte key. Under -m only a fill tells a wrong word or stride from stock's reads. */
#include <stdint.h>

extern const uint8_t selftest_key_object[4][12];

void selftest_08026156(uint8_t *key)
{
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            key[4 * i + j] = selftest_key_object[i][4 + j];
}
