/* mot2_002_081's version header at image offset 0x200; CRC and size are written after the link. */
#include <stdint.h>

struct AppHeader {
    char version[12];
    uint8_t crc[2];
    uint8_t size[4];
    uint8_t reserved[14];
};

__attribute__((section(".app_header"), used)) const struct AppHeader appHeader = {"mot2_002_081", {0}, {0}, {0}};
