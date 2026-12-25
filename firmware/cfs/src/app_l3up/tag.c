/* cfs0 app: a spool's tag (log tag "tag"): found and read by the FM15L013 security chip, or on boxes without it by the
 * FM176xx readers; the tag manager (rfid_mgr_fila_*) that counts the filament a print takes and writes it back to the
 * tag; and the shell command rfid. */
#include "app_l3up.h"

#define KEY_ADDR 0x60
#define KEY_BYTES 16
#define TAG_TEXT_BLOCKS 3
#define TAG_BLOCK_BYTES 16
#define RAW_BLOCK_1 4
#define RAW_BLOCK_2 8
#define RAW_BYTES 20
#define REC_UID 2
#define TAG_TRY_MS 10
#define TAG_NONE 1
#define TAG_FAILED 1
#define SLOT_WRONG 5
#define UID_BYTES_MIFARE 4
#define UID_BYTES_FM15 7
#define TOTAL_MIN_MM 10000
#define PERCENT_NEAR_FULL 90
#define PERCENT_SLACK 10
#define PERCENT_ADDED 5
#define BACK_MM 15
#define BACK_MS 30000
#define IDLE_MAX_MM 500.0f
#define COUNT_FROM_MM 10.0f
#define UNREAD_MAX 20
#define TAG_WRITE_MM 280
#define SAVE_TRIES 3
#define FILA_SLOT_NONE CFS_SLOTS
#define SHELL_NOT_READY (-255)

#define LOG(head, ...)                                                                                                 \
    do {                                                                                                               \
        rt_kprintf(head);                                                                                              \
        rt_kprintf(__VA_ARGS__);                                                                                       \
        rt_kprintf("\033[0m\n");                                                                                       \
    } while (0)
#define LOG_D(...) LOG("\033[0m[D/tag] ", __VA_ARGS__)
#define LOG_I(...) LOG("\033[32m[I/tag] ", __VA_ARGS__)

static struct fm15_tag *reader_tag(uint8_t reader, uint8_t antenna)
{
    return &g_rfid_readers[(uint8_t)(reader * 2 + antenna)];
}

static char hex_digit(uint8_t v)
{
    return (char)(v < 10 ? '0' + v : 'A' - 10 + v);
}

/* A tag that is no MIFARE Classic one has its text packed in the first 20 bytes behind block 4, a digit a nibble. */
static int raw_text_read(uint8_t reader, struct tag_text *text)
{
    uint8_t raw[2 * TAG_BLOCK_BYTES];
    char *out = text->month;

    if (rfid_card_read_2(reader, RAW_BLOCK_1, raw)) {
        rt_kprintf("read vector 4 is failed!\n");
        return TAG_FAILED;
    }
    if (rfid_card_read_2(reader, RAW_BLOCK_2, raw + TAG_BLOCK_BYTES)) {
        rt_kprintf("read vector 8 is failed!\n");
        return TAG_FAILED;
    }
    for (uint8_t i = 0; i < RAW_BYTES; i++) {
        out[2 * i] = hex_digit(raw[i] >> 4);
        out[2 * i + 1] = hex_digit(raw[i] & 0x0f);
    }
    return 0;
}

static int block_text_read(uint8_t reader, const uint8_t *uid, struct tag_text *text)
{
    uint8_t key[8], sealed[TAG_BLOCK_BYTES], plain[TAG_BLOCK_BYTES];
    uint8_t *out = (uint8_t *)text;
    size_t left = sizeof *text;

    rfid_derive_key(uid, key);
    for (int i = 0; i < TAG_TEXT_BLOCKS; i++) {
        if (rfid_block_auth_read(reader, uid, key, g_tag_blocks[i], sealed)) {
            if (i > 0)
                __aeabi_memclr(text, sizeof *text);
            rt_kprintf("read vector %d is failed!\n", g_tag_blocks[i]);
            return TAG_FAILED;
        }
        rfid_block_decrypt(sealed, plain);
        size_t n = left < TAG_BLOCK_BYTES ? left : TAG_BLOCK_BYTES;
        __aeabi_memcpy(out, plain, n);
        out += n;
        left -= n;
    }
    return 0;
}

/* Stock's callers pass a third argument, 1, that nothing reads. */
int rfid_init_info_read_fm176xx(uint8_t reader, uint8_t antenna, int unread)
{
    struct tag_text *text = &g_tag_text[reader][antenna];

    (void)unread;
    LOG_D("%s %d, %d\n", __func__, reader, antenna);
    if (rfid_record_unready(reader, antenna) ? raw_text_read(reader, text)
                                             : block_text_read(reader, &g_rfid_rec[reader][antenna][REC_UID], text))
        return TAG_FAILED;
    __aeabi_memcpy(reader_tag(reader, antenna)->data, text, sizeof *text);
    return 0;
}

/* 0 when a tag answers at the antenna, else what went wrong, 2 being more than one tag. */
int rfid_tag_find(uint8_t reader, uint8_t antenna)
{
    struct fm15_tag *tag = reader_tag(reader, antenna);

    if (secure_chip_get())
        return rfid_detect_tag(tag);
    int error = rfid_card_activate(reader, antenna);
    if (error == 0)
        __aeabi_memcpy(&tag->info, g_rfid_rec[reader][antenna], sizeof tag->info);
    return error;
}

/* The tag's text into g_tag_text: 0, or 1 after so many tries. */
int rfid_tag_read(uint8_t reader, uint8_t antenna, uint8_t tries)
{
    struct fm15_tag *tag = reader_tag(reader, antenna);

    for (uint8_t i = 0; i < tries; i++) {
        if (secure_chip_get()) {
            if (i > 0 && rfid_detect_tag(tag))
                continue;
            if (fm15_tag_read(tag) == 0) {
                __aeabi_memcpy(&g_tag_text[reader][antenna], tag->data, sizeof(struct tag_text));
                return 0;
            }
        } else {
            if (i > 0)
                rfid_card_activate(reader, antenna);
            int error = rfid_init_info_read_fm176xx(reader, antenna, 1);
            rfid_antenna_set(reader, 0);
            if (error == 0)
                return 0;
        }
        rt_thread_mdelay(TAG_TRY_MS);
    }
    return TAG_FAILED;
}

int rfid_tag_read_test(uint8_t reader, uint8_t antenna, uint8_t tries)
{
    return rfid_tag_read(reader, antenna, tries);
}

int rfid_tag_read_aging(uint8_t reader, uint8_t antenna, uint8_t tries)
{
    return rfid_tag_read(reader, antenna, tries);
}

/* The found tag's UID and its length, 0 for none. */
uint8_t rfid_uid_get(uint8_t reader, uint8_t antenna, uint8_t *uid)
{
    uint8_t index = (uint8_t)(reader * 2 + antenna);

    if (index >= CFS_SLOTS)
        return 0;
    const struct fm15_tag_info *info = &g_rfid_readers[index].info;
    if (info->uid_len < UID_BYTES_MIFARE)
        return 0;
    __aeabi_memcpy(uid, info->uid, info->uid_len);
    return info->uid_len;
}

/* The key the box keeps in its EEPROM, read once; key may be NULL. */
int rfid_key_read(uint8_t *key)
{
    if (!rfid_key_cached && eeprom_read(KEY_ADDR, g_rfid_key, KEY_BYTES) == 0) {
        LOG_D("rfid key read ok! 0x%02x 0x%02x\n", g_rfid_key[0], g_rfid_key[1]);
        rfid_key_cached = 1;
    }
    if (key)
        __aeabi_memcpy(key, g_rfid_key, KEY_BYTES);
    return KEY_BYTES;
}

int rfid_slot_tag_find(uint8_t slot, uint8_t tries)
{
    if (slot >= CFS_SLOTS)
        return SLOT_WRONG;
    struct fm15_tag *tag = &g_rfid_readers[slot];
    tag->info.uid_len = 0;
    for (;;) {
        int error = rfid_detect_tag(tag);
        if (error != TAG_NONE)
            return error;
        if (tries == 0 || --tries == 0)
            return TAG_NONE;
    }
}

int rfid_mgr_fila_print(uint8_t slot)
{
    LOG_D("%s ch=%d", __func__, slot);
    if (slot >= CFS_SLOTS)
        return SLOT_WRONG;
    struct fila *f = &g_fila[slot];
    f->pos = filament_mm(slot);
    f->state = FILA_PRINT;
    f->due = 0;
    g_fila_slot = slot;
    g_fila_writes.total_mm = 0;
    LOG_D("%s: %d.%02dmm\n", __func__, (int)f->pos, hundredths_abs(f->pos));
    return 0;
}

int rfid_mgr_fila_idle(uint8_t slot)
{
    LOG_D("%s ch=%d", __func__, slot);
    if (slot >= CFS_SLOTS)
        return SLOT_WRONG;
    struct fila *f = &g_fila[slot];
    float now = filament_mm(slot);
    float fed = now - f->pos;
    f->pos = now;
    f->state = FILA_IDLE;
    if (fed > 0.0f && float_bits(fed) < float_bits(IDLE_MAX_MM))
        f->used_inc += (uint32_t)fed;
    g_fila_slot = FILA_SLOT_NONE;
    return 0;
}

int rfid_mgr_fila_back(uint8_t slot)
{
    LOG_D("%s ch=%d", __func__, slot);
    if (slot >= CFS_SLOTS)
        return SLOT_WRONG;
    struct fila *f = &g_fila[slot];
    f->pos = filament_mm(slot);
    f->state = FILA_BACK;
    f->due = 1;
    f->used_inc += BACK_MM;
    f->back_tick = rt_tick_get();
    g_fila_slot = slot;
    return 0;
}

static uint32_t digit(char c)
{
    uint32_t v = (uint32_t)(uint8_t)c - '0';

    return v < 10 ? v : 0;
}

/* A slot's tag just read and its spool measured at percent: the record starts over. A tag that keeps its use says less
 * than was measured when the box missed some of it; then the use is brought up to what was measured. */
int rfid_mgr_fila_save(uint8_t slot, uint8_t percent)
{
    LOG_D("%s ch=%d, percent=%d", __func__, slot, percent);
    if (slot >= CFS_SLOTS)
        return SLOT_WRONG;
    struct fila *f = &g_fila[slot];
    __aeabi_memcpy4(&f->tag, &g_rfid_readers[slot], sizeof f->tag);
    f->percent = percent;
    f->used_inc = 0;
    f->known = 1;
    const char *metres = ((const struct tag_text *)f->tag.data)->length;
    uint32_t total = (digit(metres[1]) * 100 + digit(metres[2]) * 10 + digit(metres[3])) * 1000;
    if (f->tag.info.uid_len != UID_BYTES_MIFARE) {
        if (f->tag.total < TOTAL_MIN_MM)
            f->tag.total = total;
        else
            total = f->tag.total;
    }
    f->total_mm = total;
    LOG_D("%s total_mm=%d", __func__, f->total_mm);
    if (f->tag.info.uid_len != UID_BYTES_FM15)
        return 0;
    uint32_t used = f->tag.used, most = f->total_mm * 103 / 100;
    uint32_t left = used < most ? (most - used) * 100 / most : 0;
    if (percent < PERCENT_NEAR_FULL && left > percent + (uint32_t)PERCENT_SLACK) {
        left = percent + (uint32_t)PERCENT_ADDED;
        uint32_t used_mm = (100 - left) * f->total_mm / 100;
        if (used < used_mm)
            f->used_inc = used_mm - used;
        LOG_D("%s used_mm=%dmm used_inc=%dmm", __func__, used_mm, f->used_inc);
        f->due = 1;
    }
    engine_percent_set(slot, (uint8_t)left);
    return 0;
}

/* Counts a write of the tag, *result being the good or the failed ones, once per 280 mm; shown while the test flag is on. */
static void tag_write_count(const struct fila *f, uint32_t *result, uint32_t used)
{
    static const char format[] = "rfid write used=%dmm,percent=%d: find=%d,write=%d,error=%d\n";
    struct fila_writes *w = &g_fila_writes;

    if (used - w->used_mm < TAG_WRITE_MM)
        return;
    w->used_mm = used;
    ++*result;
    w->found++;
    if (prints_to_uart()) {
        rt_kprintf(format, f->tag.used, f->tag.unused_pct, w->found, w->written, w->failed);
        printf(format, f->tag.used, f->tag.unused_pct, w->found, w->written, w->failed);
    }
}

static void fila_tag_update(uint8_t slot, struct fila *f)
{
    uint32_t before = f->tag.used;
    uint32_t used = before + f->used_inc;

    if (fm15_life_update(&f->tag, used)) {
        f->tag.used = before;
        tag_write_count(f, &g_fila_writes.failed, used);
        return;
    }
    f->used_inc = 0;
    f->due = 0;
    tag_write_count(f, &g_fila_writes.written, used);
    engine_percent_set(slot, (uint8_t)f->tag.unused_pct);
}

/* A tag at a slot without one, unless it is the neighbour's: read, and the spool taken as full. */
static void fila_tag_new(uint8_t slot, const struct fm15_tag_info *info)
{
    const struct fila *beside = &g_fila[g_fila_neighbour[slot]];
    uint8_t reader = slot >> 1, antenna = slot & 1;

    if (beside->known && info->uid_len == beside->tag.info.uid_len &&
        memcmp(info->uid, beside->tag.info.uid, info->uid_len) == 0)
        return;
    if (rfid_tag_read(reader, antenna, SAVE_TRIES))
        return;
    LOG_I("fila save:CH%d,NUM=%d,ID=%02X %02X %02X %02X...", slot + 1, info->uid_len, info->uid[0], info->uid[1],
          info->uid[2], info->uid[3]);
    engine_tag_text_set(slot, &g_tag_text[reader][antenna]);
    rfid_mgr_fila_save(slot, 100);
}

/* What the print pulled since the last count; 1 when the slot's share of it is counted, 0 when it is too little, and
 * *counted when it was 10 mm or more. */
static int fila_count(uint8_t slot, struct fila *f, float now, int *counted)
{
    float fed = now - f->pos;

    if (!f->due && float_bits(fed) < float_bits(COUNT_FROM_MM))
        return 0;
    if (float_bits(fed) >= float_bits(COUNT_FROM_MM)) {
        LOG_D("%s pos: %d.%02dmm\n", "rfid_mgr_fila_task", (int)now, hundredths_abs(now));
        uint32_t mm = (uint32_t)fed;
        f->pos += (float)mm;
        f->used_inc += mm;
        f->due = 1;
        *counted = 1;
        g_fila_writes.total_mm += mm;
        LOG_D("%s: %d.%02dmm,used=%dmm,total=%dmm\n", "rfid_mgr_fila_task", (int)f->pos, hundredths_abs(f->pos), mm,
              g_fila_writes.total_mm);
    }
    if (f->known && f->tag.info.uid_len == UID_BYTES_MIFARE) {
        f->due = 0;
        if (f->total_mm == 0)
            return 0;
        uint8_t used = (uint8_t)(f->used_inc * 100 / f->total_mm);
        if (f->percent > 100)
            return 0;
        uint8_t left = f->percent > used ? (uint8_t)(f->percent - used) : 0;
        if (g_fila_percent == left)
            return 0;
        g_fila_percent = left;
        engine_percent_set(slot, left);
        LOG_D("%s old percent=%d", "rfid_mgr_fila_task", left);
    }
    return 1;
}

/* The preload thread's other half, each millisecond: the printing slot's use counted and written to its tag while the
 * tag passes the reader. */
void rfid_mgr_fila_task(void)
{
    uint8_t slot = g_fila_slot;
    int counted = 0;

    if (slot >= CFS_SLOTS)
        return;
    struct fila *f = &g_fila[slot];
    const struct fm15_tag_info *info = &g_rfid_readers[slot].info;
    float now = filament_mm(slot);
    if (f->state == FILA_IDLE)
        return;
    if (f->state == FILA_BACK) {
        if (rt_tick_get() - f->back_tick > BACK_MS) {
            rfid_mgr_fila_idle(slot);
            return;
        }
        if (f->known && f->tag.info.uid_len == UID_BYTES_FM15 && f->used_inc)
            f->due = 1;
        f->unread = 0;
    } else if (!fila_count(slot, f, now, &counted)) {
        return;
    }
    if (!f->due)
        return;
    uint8_t tries = 1;
    if (f->state == FILA_PRINT) {
        f->due = 0;
        tries = 2;
    }
    int error = rfid_slot_tag_find(slot, tries);
    if (error) {
        if (error == TAG_NONE && counted)
            f->unread++;
        return;
    }
    if (!f->known) {
        if (f->unread > UNREAD_MAX) {
            LOG_D("not_tag_cnt=%d", f->unread);
            fila_tag_new(slot, info);
        }
        f->unread = 0;
        return;
    }
    if (info->uid_len != UID_BYTES_FM15) {
        f->due = 0;
        return;
    }
    if (memcmp(info->uid, f->tag.info.uid, UID_BYTES_FM15) == 0)
        fila_tag_update(slot, f);
}

struct tag_field {
    const char *name;
    uint8_t at;
    uint8_t length;
};
#define FIELD(name, member) {name, offsetof(struct tag_text, member), sizeof((struct tag_text *)0)->member}
static const struct tag_field tag_fields[] = {
    FIELD("year", year),         FIELD("month", month), FIELD("day", day),       FIELD("supplier", supplier),
    FIELD("batch", batch),       FIELD("mat id", material), FIELD("color", color), FIELD("len", length),
    FIELD("number", number),     FIELD("reserve", reserve)};

void tag_text_print(uint8_t reader, uint8_t antenna)
{
    const char *text = (const char *)&g_tag_text[reader][antenna];
    int to_uart = prints_to_uart();

    rt_kprintf("------------base %d info-------------\n", reader);
    if (to_uart)
        printf("------------base %d info-------------\n", reader);
    for (const struct tag_field *f = tag_fields; f < tag_fields + sizeof tag_fields / sizeof *tag_fields; f++) {
        rt_kprintf("%s is ", f->name);
        if (to_uart)
            printf("%s is ", f->name);
        for (uint8_t i = 0; i < f->length; i++) {
            rt_kprintf("%c", text[f->at + i]);
            if (to_uart)
                printf("%c", text[f->at + i]);
        }
        rt_kprintf("\n");
        if (to_uart)
            printf("\n");
    }
}

void tag_high_print(uint8_t reader, uint8_t antenna)
{
    rt_kprintf("------------high %d info-------------\n", reader);
    rt_kprintf("now length = %d\n", (int)g_tag_high[reader][antenna].length);
}

void rfid_reader_start(uint8_t reader)
{
    secure_chip_detect();
    if (secure_chip_get() == 1)
        fm15_init();
    else
        rfid_i2c_init(reader);
}

static const char usage_init[] = "rfid init     <card id>               -rfid connect card\n";
static const char usage_write[] = "rfid write    <card id>  <base/high>  -rfid card write init data\n";
static const char usage_read[] = "rfid read     <card id>  <base/high>  -rfid card read data\n";

static int shell_init(int argc, char **argv)
{
    if (argc != 3) {
        rt_kprintf(usage_init);
        return 0;
    }
    if (!secure_chip_get())
        rt_kprintf("fm176xx\n");
    rfid_tag_find((uint8_t)atoi(argv[2]), 0);
    g_rfid_shell_ready = 1;
    return 0;
}

static int shell_read(int argc, char **argv)
{
    if (argc == 4 && strcmp(argv[3], "base") == 0) {
        if (rfid_tag_read((uint8_t)atoi(argv[2]), 0, 2))
            rt_kprintf("read failed!\n");
        else
            tag_text_print((uint8_t)atoi(argv[2]), 0);
    } else if (argc != 4 || strcmp(argv[3], "high")) {
        rt_kprintf(usage_read);
    }
    return 0;
}

static int shell_key(void)
{
    rt_kprintf("key:");
    for (uint8_t i = 0; i < KEY_BYTES; i++)
        rt_kprintf("%02X ", fm15_key[i]);
    rt_kprintf("\n");
    return 0;
}

/* write only checks its arguments, and so does read's "high". */
int rfid_shell(int argc, char **argv)
{
    if (argc > 1) {
        if (strcmp(argv[1], "init") == 0)
            return shell_init(argc, argv);
        if (!g_rfid_shell_ready) {
            rt_kprintf("Please using 'rfid init <card id>' first.\n");
            return SHELL_NOT_READY;
        }
        if (strcmp(argv[1], "write") == 0) {
            if (argc < 4 || (strcmp(argv[3], "base") && strcmp(argv[3], "high")))
                rt_kprintf(usage_write);
            return 0;
        }
        if (strcmp(argv[1], "read") == 0)
            return shell_read(argc, argv);
        if (strcmp(argv[1], "key") == 0)
            return shell_key();
        if (strcmp(argv[1], "show") == 0) {
            tag_text_print((uint8_t)atoi(argv[2]), 0);
            return 0;
        }
    }
    rt_kprintf("Usage: \n");
    rt_kprintf(usage_init);
    rt_kprintf(usage_write);
    rt_kprintf(usage_read);
    return 0;
}
