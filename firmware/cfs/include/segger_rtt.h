/* CFS main board reference: SEGGER RTT as cfs0_153 runs it (0x08024dc4-0x08025c17), the debug-probe console: SEGGER's
 * API (names from SEGGER_RTT.h) plus a vendor mode 4 that waits, then drops the oldest bytes. Copyright of the
 * original (c) SEGGER Microcontroller GmbH (BSD, firmware/LICENSE.segger). GPLv3. */
#ifndef SEGGER_RTT_H
#define SEGGER_RTT_H

#include <stdarg.h>
#include <stddef.h>

#include "clib.h"

#define RTT_MAX_UP 3
#define RTT_MAX_DOWN 3

#define RTT_MODE_NO_BLOCK_SKIP 0
#define RTT_MODE_NO_BLOCK_TRIM 1
#define RTT_MODE_BLOCK_IF_FIFO_FULL 2
#define RTT_MODE_WAIT_THEN_DROP 4
#define RTT_MODE_MASK 7

#define RTT_PRINTF_LEFT 1u
#define RTT_PRINTF_ZERO 2u
#define RTT_PRINTF_SIGN 4u
#define RTT_PRINTF_HASH 8u

/* One ring, up (target to host) or down; the probe reads and writes the offsets behind the core's back. */
typedef struct {
    const char *name;
    char *data;
    unsigned size;
    volatile unsigned wr_off;
    volatile unsigned rd_off;
    unsigned flags;
} rtt_buffer;

/* The control block the probe finds by its id "SEGGER RTT" (SEGGER_RTT_CB's layout). */
typedef struct {
    char id[16];
    int max_up;
    int max_down;
    rtt_buffer up[RTT_MAX_UP];
    rtt_buffer down[RTT_MAX_DOWN];
} rtt_control_block;

typedef struct {
    char *buffer;
    unsigned size;
    unsigned count;
    int status;
    unsigned index;
} rtt_printf_desc;

extern rtt_control_block _SEGGER_RTT;
extern char rtt_up_buffer[1024];
extern char rtt_down_buffer[32];
extern unsigned char rtt_active_terminal;
extern unsigned rtt_wait_credit;
extern unsigned rtt_wait_reload;

/* The M4's udiv and sdiv give 0 for a zero divisor (DIV_0_TRP clear) and sdiv INT_MIN / -1 gives INT_MIN; C leaves
 * all three undefined. */
__attribute__((always_inline)) static inline unsigned rtt_udiv(unsigned n, unsigned d)
{
    return d ? n / d : 0;
}

__attribute__((always_inline)) static inline int rtt_sdiv(int n, int d)
{
    if (d == 0)
        return 0;
    if (d == -1)
        return (int)(0u - (unsigned)n);
    return n / d;
}

extern const char rtt_terminal_name[9];
/* The digit tables are 16 bytes with no NUL, as in stock. */
extern __attribute__((nonstring)) const char rtt_terminal_digits[16];
extern const char rtt_init_id[17];
extern __attribute__((nonstring)) const char rtt_hex_digits[16];

void rtt_init(void);
unsigned rtt_write_blocking(rtt_buffer *ring, const char *data, unsigned count);
unsigned rtt_write_wait(rtt_buffer *ring, const char *data, unsigned count);
void rtt_write_no_check(rtt_buffer *ring, const char *data, unsigned count);
void rtt_post_terminal_switch(rtt_buffer *ring, unsigned char terminal);
unsigned rtt_avail_write_space(const rtt_buffer *ring);
void rtt_store_char(rtt_printf_desc *desc, char c);
void rtt_print_unsigned(rtt_printf_desc *desc, unsigned value, unsigned base, unsigned digits, unsigned field_width,
                        unsigned flags);
void rtt_print_int(rtt_printf_desc *desc, int value, unsigned base, unsigned digits, unsigned field_width,
                   unsigned flags);

unsigned SEGGER_RTT_ReadUpBufferNoLock(unsigned index, void *data, unsigned size);
unsigned SEGGER_RTT_ReadNoLock(unsigned index, void *data, unsigned size);
unsigned SEGGER_RTT_ReadUpBuffer(unsigned index, void *data, unsigned size);
unsigned SEGGER_RTT_Read(unsigned index, void *data, unsigned size);
void SEGGER_RTT_WriteWithOverwriteNoLock(unsigned index, const void *data, unsigned count);
unsigned SEGGER_RTT_WriteSkipNoLock(unsigned index, const void *data, unsigned count);
unsigned SEGGER_RTT_WriteDownBufferNoLock(unsigned index, const void *data, unsigned count);
unsigned SEGGER_RTT_WriteNoLock(unsigned index, const void *data, unsigned count);
unsigned SEGGER_RTT_WriteDownBuffer(unsigned index, const void *data, unsigned count);
unsigned SEGGER_RTT_Write(unsigned index, const void *data, unsigned count);
unsigned SEGGER_RTT_WriteString(unsigned index, const char *s);
unsigned SEGGER_RTT_PutCharSkipNoLock(unsigned index, char c);
unsigned SEGGER_RTT_PutCharSkip(unsigned index, char c);
unsigned SEGGER_RTT_PutChar(unsigned index, char c);
int SEGGER_RTT_GetKey(void);
int SEGGER_RTT_WaitKey(void);
int SEGGER_RTT_HasKey(void);
unsigned SEGGER_RTT_HasData(unsigned index);
unsigned SEGGER_RTT_HasDataUp(unsigned index);
int SEGGER_RTT_AllocDownBuffer(const char *name, void *buffer, unsigned size, unsigned flags);
int SEGGER_RTT_AllocUpBuffer(const char *name, void *buffer, unsigned size, unsigned flags);
int SEGGER_RTT_ConfigUpBuffer(unsigned index, const char *name, void *buffer, unsigned size, unsigned flags);
int SEGGER_RTT_ConfigDownBuffer(unsigned index, const char *name, void *buffer, unsigned size, unsigned flags);
int SEGGER_RTT_SetNameUpBuffer(unsigned index, const char *name);
int SEGGER_RTT_SetNameDownBuffer(unsigned index, const char *name);
int SEGGER_RTT_SetFlagsUpBuffer(unsigned index, unsigned flags);
int SEGGER_RTT_SetFlagsDownBuffer(unsigned index, unsigned flags);
void SEGGER_RTT_Init(void);
int SEGGER_RTT_SetTerminal(unsigned char terminal);
int SEGGER_RTT_TerminalOut(unsigned char terminal, const char *s);
unsigned SEGGER_RTT_GetAvailWriteSpace(unsigned index);
unsigned SEGGER_RTT_GetBytesInBuffer(unsigned index);
int SEGGER_RTT_vprintf(unsigned index, const char *format, va_list *args);
int SEGGER_RTT_printf(unsigned index, const char *format, ...);

#endif
