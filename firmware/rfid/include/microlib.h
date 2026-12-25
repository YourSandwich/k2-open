/* RFID board reference: prototypes of the MicroLIB part written from the image (start-up, memory, float).
 * GPLv3. */
#ifndef MICROLIB_H
#define MICROLIB_H

#include <stddef.h>
#include <stdint.h>

typedef void (*region_handler)(const uint32_t *from, uint32_t *to, uint32_t size);

void __aeabi_memcpy(void *dest, const void *src, size_t n);
void __aeabi_memset(void *dest, size_t n, int c);
void __aeabi_memclr(void *dest, size_t n);
void *memset(void *s, int c, size_t n);
__attribute__((noreturn)) void __scatterload(void);
__attribute__((noreturn)) void call_main(void);
void scatterload_copy(const uint32_t *from, uint32_t *to, uint32_t size);
void scatterload_zeroinit(const uint32_t *from, uint32_t *to, uint32_t size);
uint32_t __aeabi_fmul(uint32_t a, uint32_t b);
uint32_t __aeabi_fdiv(uint32_t a, uint32_t b);
uint32_t __aeabi_ui2f(uint32_t u);
uint32_t __aeabi_f2uiz(uint32_t a);
uint32_t float_round(uint32_t value, uint32_t rest);
uint32_t float_pack(uint32_t high, uint32_t low, uint32_t sign, int32_t exp);

/* The core's register shifts: the count is the register's bottom byte, 32 or more gives 0 (Armv8-M ARM, LSL and LSR
 * (register)); in C a shift by 32 is undefined. Always inline: each stands for one instruction. */
static inline __attribute__((always_inline)) uint32_t lsl_register(uint32_t value, uint32_t count)
{
    count &= 0xFFU;
    return count < 32U ? value << count : 0U;
}

static inline __attribute__((always_inline)) uint32_t lsr_register(uint32_t value, uint32_t count)
{
    count &= 0xFFU;
    return count < 32U ? value >> count : 0U;
}

#endif
