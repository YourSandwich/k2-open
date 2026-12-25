/* Check the header of the K2 boards' firmware images (notes/mcu_update.images.md, "Layout"): at 0x20c a
 * CRC-16 (MSB first, initial value 0, no reflection or final XOR) of the whole file with 0x20c-0x211 zero, at 0x20e
 * the file size, both little-endian. Build: cc -O2 -o fw_header_check fw_header_check.c
 * Usage: fw_header_check POLY FILE...  (POLY in hex: 1021 for the older GD32 images, 8005 for the newer ones)
 * Exit: 0 every file matches, 1 a file does not, 2 a usage or read error. GPLv3. */
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { HDR_CRC = 0x20c, HDR_END = 0x212 };

static int check(const char *path, unsigned poly)
{
    FILE *f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "%s: %s\n", path, strerror(errno));
        return 2;
    }
    uint8_t hdr[HDR_END - HDR_CRC] = {0};
    unsigned crc = 0;
    unsigned long long size = 0;
    int ch;
    while ((ch = getc(f)) != EOF) {
        if (size >= HDR_CRC && size < HDR_END) {
            hdr[size - HDR_CRC] = (uint8_t)ch;
            ch = 0;
        }
        crc ^= (unsigned)ch << 8;
        for (int k = 0; k < 8; k++)
            crc = (crc & 0x8000) ? ((crc << 1) ^ poly) & 0xffff : (crc << 1) & 0xffff;
        size++;
    }
    int err = ferror(f);
    fclose(f);
    if (err) {
        fprintf(stderr, "%s: read error\n", path);
        return 2;
    }
    if (size < HDR_END) {
        fprintf(stderr, "%s: %llu bytes, shorter than the header\n", path, size);
        return 2;
    }
    unsigned stored = hdr[0] | (unsigned)hdr[1] << 8;
    unsigned long long stored_size = hdr[2] | (unsigned long long)hdr[3] << 8 | (unsigned long long)hdr[4] << 16 |
                                     (unsigned long long)hdr[5] << 24;
    int ok = stored == crc && stored_size == size;
    printf("%s: crc stored 0x%04x computed 0x%04x, size stored %llu file %llu: %s\n", path, stored, crc, stored_size,
           size, ok ? "match" : "MISMATCH");
    return ok ? 0 : 1;
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr, "usage: %s POLY FILE...  (POLY in hex: 1021 or 8005)\n", argv[0]);
        return 2;
    }
    char *end;
    errno = 0;
    unsigned long poly = strtoul(argv[1], &end, 16);
    if (argv[1][0] == '\0' || *end != '\0' || errno || poly == 0 || poly > 0xffff) {
        fprintf(stderr, "bad POLY %s\n", argv[1]);
        return 2;
    }
    int rc = 0;
    for (int a = 2; a < argc; a++) {
        int r = check(argv[a], (unsigned)poly);
        if (r > rc)
            rc = r;
    }
    return rc;
}
