/* mot_023 0x7796: a float as text with 1-6 decimals, in the next of four 15-byte buffers. The value is always
 * printed with a leading minus that a positive value then loses; with 0 or more than 6 decimals nothing is printed
 * and the buffer's earlier text comes back (shifted by one for a positive value), as in stock. GPLv3. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "out.h"
#include "rvops.h"

uint16_t ftoa_idx;

char *ftoa(float v, uint8_t decimals)
{
    ftoa_idx = (ftoa_idx + 1) & 3;
    /* Stock tests decimals before any conversion, so 0 decimals raise no float flag. */
    if (decimals != 0) {
        uint32_t scale = 1;
        uint16_t i;
        int ip, fp;

        for (i = 0; i < decimals; i++) {
            scale *= 10;
        }
        if (v >= 0) {
            ip = fcvt_w_s(v);
        } else {
            ip = fcvt_w_s(-v);
        }
        fp = fcvt_w_s((fabsf(v) - ip) * scale);
        switch (decimals) {
        case 1:
            sprintf(ftoa_buf[ftoa_idx], "-%d.%01d", ip, fp);
            break;
        case 2:
            sprintf(ftoa_buf[ftoa_idx], "-%d.%02d", ip, fp);
            break;
        case 3:
            sprintf(ftoa_buf[ftoa_idx], "-%d.%03d", ip, fp);
            break;
        case 4:
            sprintf(ftoa_buf[ftoa_idx], "-%d.%04d", ip, fp);
            break;
        case 5:
            sprintf(ftoa_buf[ftoa_idx], "-%d.%05d", ip, fp);
            break;
        case 6:
            sprintf(ftoa_buf[ftoa_idx], "-%d.%06d", ip, fp);
            break;
        default:
            break;
        }
    }
    if (v >= 0) {
        strcpy(ftoa_buf[ftoa_idx], ftoa_buf[ftoa_idx] + 1);
    }
    return ftoa_buf[ftoa_idx];
}
