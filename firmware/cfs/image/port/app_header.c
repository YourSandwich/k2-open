/* The header at 0x08003200 that the updater and the loader read: the version, then CRC and size, which app_header.py fills
 * after the link, then zeros. The number is none of Creality's, so that a box says which image it runs. GPLv3. */
#include <stdint.h>

__attribute__((section(".app_header"), used)) const uint8_t app_header[32] = "cfs0_900_000";
