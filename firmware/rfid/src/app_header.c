/* RFID board reference: the app header stock's bootloader update writes with the image, at file offset 0x200
 * (0x08003200): the 12-byte version, then the CRC-16 and the size, which app_header.py fills after the link. GPLv3. */
#include <stdint.h>

__attribute__((section(".app_header"), used)) const uint8_t app_header[18] = "rfd0_000_010";
