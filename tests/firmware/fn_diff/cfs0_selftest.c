/* call_diff's selftest fixtures: C for stock's 0x080228da (sets bit 0 of the word at base + 8 unless set), 0x0800ce86
 * (fills an object, its own entry and its caller's among the fields), 0x08005654 (a LOG_D line), 0x08005444 (copies 40
 * bytes from ours' own strings), RT-Thread's PRIMASK pair 0x080160dc and 0x080160e4 (and a twin whose mutant reads an
 * entry register), 0x08011c02 (stores the flash device's address in RAM), 0x08017908 (asserts with an odd image
 * string), 0x080120c0 (aging_over_4, right on listed floats only), 0x08014576 (passes a frame pointer),
 * 0x08026102 (a 6-byte key in its frame) and 0x0800e97e (a deadline on the tick). */
#include <stddef.h>
#include <stdint.h>

#include "cfs0_selftest_stock.h"

void selftest_080228da(uint32_t base)
{
    volatile uint32_t *ctl = (volatile uint32_t *)(base + 8u);

    if (!(*ctl & 1u))
        *ctl |= 1u;
}

struct selftest_enc {
    uint32_t at_00;
    int32_t bits;
    int32_t full;
    int32_t dir;
    uint16_t single;
    uint16_t at_12;
    float scale;
    uint8_t at_18[0x28];
    void (*init)(struct selftest_enc *);
    void (*caller)(void);
};

void selftest_0800ce12(void);

void selftest_0800ce86(struct selftest_enc *e)
{
    e->init = selftest_0800ce86;
    e->caller = selftest_0800ce12;
    e->dir = 1;
    e->bits = 15;
    e->full = 32768;
    e->single = 0;
    e->at_12 = 0;
    e->scale = -1.0f;
}

extern uint8_t selftest_g_control[16];
int rt_kprintf(const char *fmt, ...);

void selftest_08005654(uint32_t slot)
{
    selftest_g_control[4u + slot] = 0;
    selftest_g_control[8u + slot] = 2;
    selftest_g_control[0] = 1;
    rt_kprintf("\033[0m[D/preloading] ");
    rt_kprintf("%d realtime pullout", slot);
    rt_kprintf("\033[0m\n");
}

void selftest_08005654_s(uint32_t slot) __attribute__((alias("selftest_08005654")));
void selftest_08005654_ss(uint32_t slot) __attribute__((alias("selftest_08005654")));

void selftest_08005654_short(uint32_t slot)
{
    selftest_g_control[4u + slot] = 0;
    selftest_g_control[8u + slot] = 2;
    selftest_g_control[0] = 1;
    rt_kprintf("\033[0m\n");
}

uint32_t selftest_080160dc(void)
{
    uint32_t level;
    __asm__ volatile("mrs %0, primask\n\tcpsid i" : "=r"(level) : : "memory");
    return level;
}

void selftest_080160e4(uint32_t level)
{
    __asm__ volatile("msr primask, %0" : : "r"(level) : "memory");
}

/* The same read inside an IT block: call_diff leaves it a fault, as it cannot step the IT state past it. */
uint32_t selftest_080160dc_it(void)
{
    uint32_t level = 0;
    __asm__ volatile("cmp %0, %0\n\tit eq\n\tmrseq %0, primask" : "+r"(level) : : "cc");
    return level;
}

struct selftest_mem_dev {
    uint32_t base;
    uint16_t pages;
    const char *name;
    uint32_t page_size;
};

const struct selftest_mem_dev selftest_gd32_flash = {0x0807f800, 1, "gd32_flash", 0x800};
extern const struct selftest_mem_dev *selftest_flash_part[4];
void selftest_list_append(void *node, const void *data);

int selftest_08011c02(void)
{
    selftest_flash_part[0] = &selftest_gd32_flash;
    selftest_list_append(&selftest_flash_part[1], &selftest_gd32_flash.name);
    return 0;
}

const char selftest_completion_func[] __attribute__((aligned(4))) = "rt_completion_init";
void selftest_assert(const char *expr, const char *func, uint32_t line);

/* Stock stores the flag, then the list's prev, then its next; volatile keeps that order, so NULL faults where stock's
 * does. */
void selftest_08017908(volatile uint32_t *c)
{
    if (!c)
        selftest_assert("completion != RT_NULL", selftest_completion_func, 26);
    uint32_t level = selftest_080160dc();
    c[0] = 0;
    c[2] = (uint32_t)(uintptr_t)&c[1];
    c[1] = (uint32_t)(uintptr_t)&c[1];
    selftest_080160e4(level);
}

/* The NULL path of selftest_08017908 asserting with line 27 where stock's passes 26: an ending call's arguments
 * show. The split literal keeps the text cfs0_selftest_mutants.txt replaces in selftest_08017908 unique. */
void selftest_08017908_line(volatile uint32_t *c)
{
    if (!c)
        selftest_assert("completion != " "RT_NULL", selftest_completion_func, 27);
}

extern uint8_t selftest_g_aging[7];

/* For stock's aging_over_4 0x080120c0 (a float's bits against 1.0f in modes 0 and 3, 0.95f in 1 and 2): right only
 * at 0.5 and 1.5, so any float drawn off f(...)'s list shows. */
uint8_t selftest_080120c0(uint8_t mode, float v)
{
    if (v != 0.5f && v != 1.5f)
        return 2;
    if (mode > 3 || v == 0.5f)
        return 0;
    selftest_g_aging[2] = 4;
    return 1;
}

/* rt_hw_interrupt_enable's twin whose mutant reads r8, never written here: an IT block that drops a write and leaves a
 * callee-saved register's entry value in place. */
void selftest_080160e4_r8(uint32_t level)
{
    uint32_t keep = 0;
    __asm__ volatile("mov %0, %0" : "+r"(keep));
    __asm__ volatile("msr primask, %0" : : "r"(level | keep) : "memory");
}

uint32_t selftest_fm15_init(void);
void selftest_fm15_i2c_start(void);
void selftest_fm15_i2c_write(uint32_t byte, uint8_t *ack);
void selftest_fm15_i2c_stop(void);
int32_t selftest_rt_thread_mdelay(int32_t ms);

/* firmware/cfs/src/des_fm15/fm15l013.c's rfid_fm15l013_check (0x08014576): the probe writes the ack into its frame. */
uint8_t selftest_08014576_c(void)
{
    uint8_t ack, retry;

    selftest_fm15_init();
    for (retry = 0; retry < 3; retry++) {
        selftest_fm15_i2c_start();
        selftest_fm15_i2c_write(0xE2, &ack);
        selftest_fm15_i2c_stop();
        if (ack == 0)
            break;
        selftest_rt_thread_mdelay(10);
        rt_kprintf("retry %d\n", retry);
    }
    rt_kprintf("%s ret=%d\n", "rfid_fm15l013_check", ack);
    return ack;
}

void selftest_rfid_derive_key(const uint8_t *uid, uint8_t *out);
void selftest_rfid_sector_trailer(const uint8_t *key, uint8_t *out);

/* firmware/cfs/src/aes/aes.c's rfid_trailer_from_uid (0x08026102): its 6-byte key sits in the frame, and past it the
 * frames of stock and ours hold other registers. */
void selftest_08026102(const uint8_t *uid, uint8_t *out)
{
    uint8_t key[6];

    selftest_rfid_derive_key(uid, key);
    selftest_rfid_sector_trailer(key, out);
}

extern uint8_t selftest_rfid_base[0xfc];
void __aeabi_memcpy(void *dst, const void *src, size_t n);

static const char selftest_image_end[] = SELFTEST_IMAGE_END;
static const char selftest_strcap[] = SELFTEST_STRCAP_HEAD SELFTEST_STRCAP_LAST "\x0b";

void selftest_08005444_open(uint32_t slot, const void *src)
{
    if (src)
        __aeabi_memcpy(&selftest_rfid_base[0x5cu + 40u * slot], selftest_image_end, 40u);
}

void selftest_08005444_strcap(uint32_t slot, const void *src)
{
    if (src)
        __aeabi_memcpy(&selftest_rfid_base[0x5cu + 40u * slot], selftest_strcap, 40u);
}

void selftest_hub_08011164(uint32_t on);
void selftest_hub_0801117e(uint32_t on);
uint32_t selftest_hub_08011682(void);

/* hub_run_until_idle 0x08009168, ending in 0x0801117e where stock's ends in 0x08011198: past call_diff's 64 recorded
 * calls only the index of the stub a case ended in tells the two apart. */
void selftest_08009168_end(uint32_t dir)
{
    if (dir)
        selftest_hub_0801117e(1);
    else
        selftest_hub_08011164(1);
    while (selftest_hub_08011682())
        selftest_rt_thread_mdelay(1);
    selftest_hub_0801117e(1);
}

/* object_split printing at most twice where stock prints on: a case that ends at the third print tells them apart. */
void selftest_0801d208_two(uint32_t n)
{
    if (n > 2)
        n = 2;
    while (n--)
        rt_kprintf("-");
}

int selftest_slot_output_set(uint8_t slot, uint8_t on, uint8_t save);

/* Stock's 0x0800856e with the hub's part in a helper, whose branches have no row to be judged by. */
static void selftest_hub_part(int dir, int mode)
{
    if (mode == 1)
        return;
    if (dir)
        selftest_hub_0801117e(0xff);
    else
        selftest_hub_08011164(0xff);
}

void selftest_0800856e_split(uint8_t on, int dir, int mode)
{
    if (mode != 2)
        for (uint8_t slot = 0; slot < 4; slot++)
            selftest_slot_output_set(slot, on, 0xff);
    selftest_hub_part(dir, mode);
}

int selftest_hub_pin_low(uint8_t slot);
int selftest_hub_pin_low_50ms(uint8_t slot);

/* Stock's 0x080054c4. clang ends the loop with itt hi; movhi r0, #0; pophi, where r0 is 0 already: the first of the two
 * instructions inverted alone changes nothing. */
int selftest_080054c4(void)
{
    for (uint8_t slot = 0; slot < 4; slot++)
        if (selftest_hub_pin_low(slot) && selftest_hub_pin_low_50ms(slot))
            return 1;
    return 0;
}

extern uint8_t selftest_init_flags[6];
int selftest_rfid_check(void);

/* Stock's 0x080145be, which reaches the second byte by its loop's index; clang unrolls the loop. */
void selftest_080145be(void)
{
    uint8_t state = (uint8_t)selftest_rfid_check();

    for (uint8_t i = 0; i < 2; i++)
        selftest_init_flags[4 + i] = state;
}

struct selftest_i2c_msg {
    uint16_t addr;
    uint16_t flags;
    uint16_t len;
    uint8_t *buf;
};

extern uint32_t selftest_g_aht10[5];
int selftest_i2c_transfer(uint32_t bus, struct selftest_i2c_msg *msg, uint32_t n);

/* The AHT10 reading of stock's 0x0800ced0 with the answer's bytes never looked at: right for zeros only. */
int selftest_0800ced0_blind(float *temp, float *hum)
{
    uint8_t bytes[6] = {0xac, 0x33, 0x00};
    struct selftest_i2c_msg msg = {0x38, 0, 3, bytes};

    selftest_i2c_transfer(selftest_g_aht10[1], &msg, 1);
    selftest_rt_thread_mdelay(200);
    msg.flags = 1;
    msg.len = 6;
    selftest_i2c_transfer(selftest_g_aht10[1], &msg, 1);
    *hum = 0.0f;
    *temp = -50.0f;
    return 0;
}

/* gd32_flash_register storing NULL where stock's stores the device, then ending in list_append: what a case leaves in
 * memory when it ends in a stub is compared. */
int selftest_08011c02_mem(void)
{
    selftest_flash_part[0] = 0;
    selftest_list_append(&selftest_flash_part[1], &selftest_gd32_flash.name);
    return 0;
}

void selftest_rt_thread_resume(void *thread);

/* rt_completion_done 0x08017a92 setting PRIMASK by msr where stock's disable leaves it (cpsid i is a no-op under
 * qemu-arm): the mask registers a case leaves when it ends in a stub are compared. */
void selftest_08017a92_mask(volatile uint32_t *c)
{
    if (c[0] == 1)
        return;
    selftest_080160e4(1);
    c[0] = 1;
    if (c[1] != (uint32_t)(uintptr_t)&c[1])
        selftest_rt_thread_resume((void *)(uintptr_t)(c[1] - 20u));
}

uint32_t selftest_rtt_0801d4d2(void);
uint32_t selftest_rtt_0801d536(uint32_t ms);
uint32_t selftest_input_read_4(uint32_t slot);

/* firmware/cfs/src/app_l3up/input.c's hub_pin_low_50ms (0x0800e97e): the tick is read again on each pass, against a
 * deadline set from its first read. */
uint8_t selftest_0800e97e(uint8_t slot)
{
    uint8_t high = 0;
    uint32_t start = selftest_rtt_0801d4d2(), deadline = start + selftest_rtt_0801d536(50);

    do {
        if (selftest_input_read_4(slot))
            high++;
        else
            high = 0;
        if ((int32_t)(selftest_rtt_0801d4d2() - deadline) >= 0)
            return 1;
        selftest_rt_thread_mdelay(1);
    } while (high < 2);
    return 0;
}
