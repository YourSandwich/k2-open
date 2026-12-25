/* The object at sys->logger, 0x20001ca0, 0x2c B (the decode's name; fields at stock's offsets, named by their use in
 * its constructor 0x735e and its method 0x8180 until their readers are read). GPLv3. */
#ifndef LOGGER_H
#define LOGGER_H

#include <stdint.h>

typedef struct Logger Logger;

struct Logger {
    uint32_t u32_00;
    uint32_t u32_04;
    uint16_t u16_08;
    uint16_t u16_0a;
    uint16_t u16_0c;
    uint16_t u16_0e;
    uint8_t unread_10[0x18 - 0x10];
    uint16_t version;
    uint8_t unread_1a[0x1c - 0x1a];
    const char *date;
    void (*construct)(Logger *self);
    void (*latch)(Logger *self);
    uint8_t unread_28[0x2c - 0x28];
};

void logger_construct(Logger *self);
void logger_latch(Logger *self);

#endif
