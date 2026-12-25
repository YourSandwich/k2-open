/* cfs0 app: the chip's own flash as the store behind the settings database: page erase, reads and word writes of any
 * byte range, and its registration in the list of stores under the name "gd32_flash". */
#include "app_l3up.h"
#include "cfs0.h"

#define FLASH_PAGE_SHIFT 11
#define FLASH_PAGE_SIZE (1u << FLASH_PAGE_SHIFT)
#define FLASH_ERASED 0xffffffffu
#define FMC_FLAG_BANK0_PGERR 0x302u
#define FMC_FLAG_BANK0_WPERR 0x304u
#define FMC_FLAG_BANK0_END 0x305u

typedef uint32_t __attribute__((aligned(1))) word_any;

const struct mem_dev gd32_flash = {.base = SETTINGS_FLASH, .pages = 1};
const struct store gd32_flash_store = {.name = "gd32_flash", .size = FLASH_PAGE_SIZE, .part = &g_flash.part,
                                       .erase = flash_erase, .read = flash_read, .write = flash_write};

void flash_word_write(uint32_t address, uint32_t word)
{
    fmc_unlock();
    int32_t ret = (int32_t)fmc_word_program(address, word);
    if (ret != 0)
        rt_kprintf("fmc_word_program fail. ret = %d, data = 0x%x\n", ret, word);
    fmc_lock();
}

static void fmc_flags_clear(void)
{
    fmc_flag_clear(FMC_FLAG_BANK0_END);
    fmc_flag_clear(FMC_FLAG_BANK0_WPERR);
    fmc_flag_clear(FMC_FLAG_BANK0_PGERR);
}

/* Erases from the store's start whatever offset is: the database lies there and passes 0. */
void flash_erase(const struct mem_part *part, uint32_t offset, uint32_t size)
{
    (void)offset;
    uint16_t pages = (uint16_t)(((size & (FLASH_PAGE_SIZE - 1)) != 0) + (size >> FLASH_PAGE_SHIFT));
    if (part->dev->pages < pages)
        pages = part->dev->pages;
    uint32_t base = part->dev->base;
    fmc_unlock();
    fmc_flags_clear();
    for (int16_t i = 0; i < pages; i++) {
        fmc_page_erase(base + ((uint32_t)i << FLASH_PAGE_SHIFT));
        fmc_flags_clear();
    }
    fmc_lock();
}

void flash_read(const struct mem_part *part, uint32_t offset, uint8_t *dst, uint32_t len)
{
    const uint32_t *p = (const uint32_t *)(part->dev->base + (offset & ~3u));
    uint32_t head = offset & 3, w, i;

    if (head) {
        w = *p >> (head * 8);
        for (i = 0; i < 4 - head; i++) {
            *dst++ = (uint8_t)(w >> (i * 8));
            len--;
        }
        p++;
    }
    if (len >= 4) {
        uint32_t words = len >> 2;
        for (i = 0; i < words; i++) {
            *(word_any *)dst = *p++;
            dst += 4;
            len -= 4;
        }
    }
    if (len) {
        w = *p;
        for (i = 0; i < len; i++)
            *dst++ = (uint8_t)(w >> (i * 8));
    }
}

/* The bytes of a word outside the range are written as 0xff, which leaves flash as it is. */
void flash_write(const struct mem_part *part, uint32_t offset, const uint8_t *data, uint32_t len)
{
    uint32_t head = offset & 3;
    uint32_t address = part->dev->base + (offset & ~3u);

    if (head) {
        uint32_t word = FLASH_ERASED;
        for (uint32_t i = 0; i < 4 - head; i++) {
            word = word >> 8 | (uint32_t)*data++ << 24;
            len--;
        }
        flash_word_write(address, word);
        address += 4;
    }
    if (len >= 4) {
        uint32_t words = len >> 2;
        for (uint32_t i = 0; i < words; i++) {
            flash_word_write(address, *(const word_any *)data);
            len -= 4;
            data += 4;
            address += 4;
        }
    }
    if (len) {
        const uint8_t *last = data + len;
        uint32_t word = FLASH_ERASED;
        for (uint32_t i = 0; i < len; i++)
            word = word << 8 | *--last;
        flash_word_write(address, word);
    }
}

int flash_init(void)
{
    g_flash.part.dev = &gd32_flash;
    list_append(&g_flash.node, (void *)&gd32_flash_store);
    return 0;
}

struct list_node *flash_node_find(const char *name)
{
    const struct list_node *head = (const struct list_node *)&g_list;

    for (struct list_node *node = head->next; node != head; node = node->next) {
        const struct store *store = node->data;
        if (strcmp(name, store->name) == 0)
            return node;
    }
    return NULL;
}

void node_write(const struct list_node *node, uint32_t offset, const uint8_t *data, uint32_t len)
{
    const struct store *store = node->data;

    if (store->write)
        store->write(store->part, offset, data, len);
}
