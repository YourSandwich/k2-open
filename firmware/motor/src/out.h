/* The reply buffer as the protocol code uses it. GPLv3. */
#ifndef OUT_H
#define OUT_H

#include <stdint.h>
#include "mcu.h"

void out_send_text(void);
void out_puts(const char *s);
void out_write(const void *p, uint16_t n);
void out_putc(uint8_t c);
void out_write2(const void *p, uint8_t n);

/* The text the sprintf callers build before out_puts. */
extern char out_text[256];

/* ftoa's four result buffers and the index of the last one used. */
extern char ftoa_buf[4][15];
extern uint16_t ftoa_idx;
char *ftoa(float v, uint8_t decimals);

#endif
