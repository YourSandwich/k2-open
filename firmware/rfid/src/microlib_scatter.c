/* RFID board reference, MicroLIB part written from the image: __scatterload runs each entry of the link's region
 * table, {load address, run address, size, handler}, then call_main (0x0800370c, 0x0800746a, 0x0800747a). Its
 * loop must live in registers: the zero handler clears the stack it runs on. GPLv3. */
#include "microlib.h"

extern const uint32_t region_table[];
extern const uint32_t region_table_end[];

void __scatterload(void)
{
    const uint32_t *entry;

    for (entry = region_table; entry < region_table_end; entry += 4) {
        ((region_handler)(entry[3] | 1U))((const uint32_t *)entry[0], (uint32_t *)entry[1], entry[2]);
    }
    call_main();
}

void scatterload_copy(const uint32_t *from, uint32_t *to, uint32_t size)
{
    for (; size != 0U; size -= 4U) {
        *to++ = *from++;
    }
}

void scatterload_zeroinit(const uint32_t *from, uint32_t *to, uint32_t size)
{
    for (; size != 0U; size -= 4U) {
        *to++ = 0U;
    }
}
