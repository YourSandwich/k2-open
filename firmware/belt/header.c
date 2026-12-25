/* bet0_000_001's version header at image offset 0x200, placed by Link.ld. The CRC and the size are left zero
 * here and written by build.sh after the link, as stock's were (firmware/README.md, "Image header"). */
#include <stdint.h>

struct AppHeader {
    char version[12];
    uint8_t crc[2];
    uint8_t size[4];
    uint8_t reserved[14];
};

__attribute__((section(".app_header"), used)) const struct AppHeader appHeader = {"bet0_000_001", {0}, {0}, {0}};
