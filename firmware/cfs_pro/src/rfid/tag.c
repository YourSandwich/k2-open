/* CFS Pro main board: the tags of the four channels and how much filament each spool has left,
 * 0x08011724-0x08011f4f of cfs6_236. GPLv3. */
#include "bus.h"
#include "tag.h"
#include <stdio.h>

float motor_odom_get(uint8_t ch);

#define CHANNELS 4
#define READER 0x29
#define KEY_PAGE 0x08003800
#define UID_MIFARE 4
#define UID_CREALITY 7

enum { TRACK_OFF, TRACK_ON, TRACK_STOPPING };

/* What is known about the spool of a channel; lengths in mm. */
struct fila {
    uint32_t used_new;
    uint32_t total;
    rt_tick_t stopped;
    float odom;
    uint32_t misses;
    uint8_t start_percent;
    uint8_t dirty;
    uint8_t state;
    uint8_t valid;
    struct fm15_tag tag;
    uint8_t reserved[13];
    uint8_t percent;
};

struct fm15_tag tag_slot[CHANNELS];
struct fila tag_spools[CHANNELS];
static const uint8_t tag_neighbour[CHANNELS] = {1, 0, 3, 2};
static uint8_t tag_channel = CHANNELS;
static uint32_t tag_error_count;
static uint32_t tag_find_count;
static uint32_t tag_odom_sum;
static uint32_t tag_used_last;
static uint32_t tag_write_count;

int tag_init(void)
{
    memset(tag_spools, 0, sizeof(tag_spools));
    memset(tag_slot, 0, sizeof(tag_slot));
    for (uint8_t i = 0; i < CHANNELS; i++) {
        tag_slot[i].reader = READER;
        tag_slot[i].index = i;
    }
    if (fm15_power_up() != 0)
        return 1;
    return 0;
}

uint8_t tag_uid(uint8_t ch, uint8_t *uid)
{
    if (ch >= CHANNELS)
        return 0;
    if (tag_slot[ch].info.uid_len == UID_MIFARE || tag_slot[ch].info.uid_len == UID_CREALITY) {
        memcpy(uid, tag_slot[ch].info.uid, tag_slot[ch].info.uid_len);
        return tag_slot[ch].info.uid_len;
    }
    return 0;
}

uint8_t tag_find(uint8_t ch, uint8_t tries)
{
    struct fm15_tag *slot;
    uint8_t ret;

    if (ch >= CHANNELS)
        return 1;
    slot = &tag_slot[ch];
    rfid_reader_select(ch);
    slot->info.uid_len = 0;
    do {
        ret = rfid_detect_tag(slot);
        if (ret != 1)
            return ret;
        if (tries)
            tries--;
    } while (tries);
    return 1;
}

uint8_t tag_read(uint8_t ch, uint8_t tries)
{
    struct fm15_tag *slot;
    uint8_t ret;

    if (ch >= CHANNELS)
        return 5;
    slot = &tag_slot[ch];
    if (tries < 1)
        tries = 1;
    for (uint8_t i = 0; i < tries; i++) {
        if (i != 0) {
            ret = rfid_detect_tag(slot);
            if (ret != 0)
                continue;
        }
        ret = fm15_tag_read(slot);
        if (ret == 0)
            break;
    }
    return ret;
}

static int tag(int argc, char **argv)
{
    rt_tick_t start;
    uint8_t ch, ret;

    if (argc > 1) {
        if (strcmp(argv[1], "init") == 0) {
            tag_init();
            return 0;
        }
        if (strcmp(argv[1], "find") == 0) {
            ch = atoi(argv[2]);
            start = rt_tick_get();
            ret = tag_find(ch, 1);
            log_printf(0, "find ret=%d, use:%dms", ret, rt_tick_get() - start);
            return 0;
        }
        if (strcmp(argv[1], "read") == 0) {
            ch = atoi(argv[2]);
            if (tag_find(ch, 3) == 0) {
                if (tag_read(ch, 1) == 0)
                    rfid_data_show(tag_slot[ch].data);
            }
            return 0;
        }
    }
    log_printf(0, "Usage: \n");
    log_printf(0, "tag <init>  --init\n");
    log_printf(0, "tag <find> <ch> --search tag uid\n");
    log_printf(0, "tag <read> <ch> --read tag info\n");
    return 0;
}
CONSOLE_COMMAND(tag, "tag [init/find/read]");

/* Replaces the secure element's key; it lies in a flash page of its own below the program. */
void rfid_key_write(const uint8_t *key)
{
    uint32_t copy[4];

    memcpy(copy, key, 16);
    flash_erase(KEY_PAGE, 1);
    flash_write(KEY_PAGE, copy, 4);
}

int rfid_key_read(uint8_t *key)
{
    memcpy(key, (const uint8_t *)KEY_PAGE, 16);
    return 16;
}

uint8_t tag_track_start(uint8_t ch)
{
    if (ch >= CHANNELS)
        return 5;
    tag_spools[ch].odom = motor_odom_get(ch);
    tag_spools[ch].state = TRACK_ON;
    tag_spools[ch].dirty = 0;
    tag_channel = ch;
    tag_odom_sum = 0;
    return 0;
}

uint8_t tag_track_stop(uint8_t ch)
{
    float odom, moved;

    if (ch >= CHANNELS)
        return 5;
    odom = motor_odom_get(ch);
    moved = odom - tag_spools[ch].odom;
    tag_spools[ch].odom = odom;
    tag_spools[ch].state = TRACK_OFF;
    if (moved > 0 && moved < 500)
        tag_spools[ch].used_new += (uint32_t)moved;
    tag_channel = CHANNELS;
    return 0;
}

/* Takes over the tag that was read for a channel; percent is what the printer remembers of the spool. */
uint8_t tag_save(uint8_t ch, uint8_t percent)
{
    uint32_t length = 0, used, limit, left;

    if (ch >= CHANNELS)
        return 5;
    memcpy(&tag_spools[ch].tag, &tag_slot[ch], sizeof(struct fm15_tag));
    tag_spools[ch].start_percent = percent;
    tag_spools[ch].percent = percent;
    if (percent > 100)
        tag_spools[ch].percent = 100;
    tag_spools[ch].used_new = 0;
    tag_spools[ch].valid = 1;
    if (tag_spools[ch].tag.data[25] >= '0' && tag_spools[ch].tag.data[25] <= '9')
        length += (tag_spools[ch].tag.data[25] - '0') * 100;
    if (tag_spools[ch].tag.data[26] >= '0' && tag_spools[ch].tag.data[26] <= '9')
        length += (tag_spools[ch].tag.data[26] - '0') * 10;
    if (tag_spools[ch].tag.data[27] >= '0' && tag_spools[ch].tag.data[27] <= '9')
        length += tag_spools[ch].tag.data[27] - '0';
    length *= 1000;
    if (tag_spools[ch].tag.info.uid_len == UID_MIFARE) {
        tag_spools[ch].total = length;
        return 0;
    }
    if (tag_spools[ch].tag.total < 10000)
        tag_spools[ch].tag.total = length;
    tag_spools[ch].total = tag_spools[ch].tag.total;
    if (tag_spools[ch].tag.info.uid_len == UID_CREALITY) {
        used = tag_spools[ch].tag.used;
        limit = tag_spools[ch].total * 103 / 100;
        if (used < limit) {
            left = (limit - used) * 100 / limit;
            if (left > 100)
                left = 100;
            else if (left < 1)
                left = 1;
        } else {
            left = 1;
        }
        if (percent < 90 && percent + 10 < left) {
            left = percent + 5;
            limit = (95 - percent) * tag_spools[ch].total / 100;
            if (limit > used)
                tag_spools[ch].used_new = limit - used;
            tag_spools[ch].dirty = 1;
        }
        tag_spools[ch].percent = left;
    }
    return 0;
}

uint8_t tag_clear(uint8_t ch)
{
    if (ch >= CHANNELS)
        return 5;
    tag_spools[ch].used_new = 0;
    tag_spools[ch].dirty = 0;
    tag_spools[ch].state = TRACK_OFF;
    tag_spools[ch].valid = 0;
    return 0;
}

/* Runs again and again while a channel feeds: counts what goes through and writes it to the tag when that comes by. */
void tag_track_step(void)
{
    uint8_t ch = tag_channel;
    uint8_t moved, tries, pair, percent;
    int ret;
    uint32_t length, used, old, limit;
    float odom;

    if (ch >= CHANNELS)
        return;
    odom = motor_odom_get(ch);
    if (tag_spools[ch].state == TRACK_OFF)
        return;
    if (tag_spools[ch].state == TRACK_STOPPING) {
        if (rt_tick_get() - tag_spools[ch].stopped > 30000) {
            tag_track_stop(ch);
            return;
        }
        if (tag_spools[ch].valid && tag_spools[ch].tag.info.uid_len == UID_CREALITY && tag_spools[ch].used_new != 0)
            tag_spools[ch].dirty = 1;
        tag_spools[ch].misses = 0;
        moved = 0;
    } else {
        odom -= tag_spools[ch].odom;
        if (tag_spools[ch].dirty == 0 && odom < 10)
            return;
        moved = 0;
        if (odom >= 10) {
            length = odom;
            tag_spools[ch].odom += length;
            tag_spools[ch].used_new += length;
            tag_spools[ch].dirty = 1;
            tag_odom_sum += length;
            moved = 1;
        }
        if (tag_spools[ch].valid && tag_spools[ch].tag.info.uid_len == UID_MIFARE) {
            tag_spools[ch].dirty = 0;
            if (tag_spools[ch].total != 0 && tag_spools[ch].start_percent <= 100) {
                percent = tag_spools[ch].used_new * 100 / tag_spools[ch].total;
                if (tag_spools[ch].start_percent > percent)
                    percent = tag_spools[ch].start_percent - percent;
                else
                    percent = 1;
                if (percent < 1)
                    percent = 1;
                if (tag_spools[ch].percent != percent)
                    tag_spools[ch].percent = percent;
            }
        }
    }
    if (tag_spools[ch].dirty == 0)
        return;
    if (tag_spools[ch].state == TRACK_ON) {
        tag_spools[ch].dirty = 0;
        tries = 2;
    } else {
        tries = 1;
    }
    ret = tag_find(ch, tries);
    if (ret == 0) {
        if (tag_spools[ch].valid) {
            if (tag_slot[ch].info.uid_len == UID_CREALITY) {
                if (memcmp(tag_slot[ch].info.uid, tag_spools[ch].tag.info.uid, tag_slot[ch].info.uid_len) != 0)
                    return;
                old = tag_spools[ch].tag.used;
                used = tag_spools[ch].used_new + old;
                if (fm15_life_update(&tag_spools[ch].tag, used) == 0) {
                    tag_spools[ch].used_new = 0;
                    tag_spools[ch].dirty = 0;
                    if (used - tag_used_last >= 260) {
                        tag_write_count++;
                        tag_used_last = used;
                        tag_find_count++;
                        printf("rfid write used=%dmm,percent=%d: find=%d,write=%d,error=%d\n", tag_spools[ch].tag.used,
                               tag_spools[ch].tag.unused_pct, tag_find_count, tag_write_count, tag_error_count);
                    }
                } else {
                    tag_spools[ch].tag.used = old;
                    if (used - tag_used_last >= 280) {
                        tag_error_count++;
                        tag_used_last = used;
                        tag_find_count++;
                        printf("rfid write used=%dmm,percent=%d: find=%d,write=%d,error=%d\n", tag_spools[ch].tag.used,
                               tag_spools[ch].tag.unused_pct, tag_find_count, tag_write_count, tag_error_count);
                    }
                }
                limit = tag_spools[ch].total * 103 / 100;
                if (used < limit) {
                    percent = (limit - used) * 100 / limit;
                    tag_spools[ch].percent = percent;
                    if (percent == 0)
                        tag_spools[ch].percent = 1;
                } else {
                    tag_spools[ch].percent = 1;
                }
            } else {
                tag_spools[ch].dirty = 0;
            }
        } else {
            if (tag_spools[ch].misses > 20) {
                pair = tag_neighbour[ch];
                if (!(tag_spools[pair].valid && tag_spools[pair].tag.info.uid_len == tag_slot[ch].info.uid_len &&
                      memcmp(tag_slot[ch].info.uid, tag_spools[pair].tag.info.uid, tag_slot[ch].info.uid_len) == 0)) {
                    if (tag_read(ch, 3) == 0) {
                        LOG_I("TAG", "fila save:CH%d,NUM=%d,ID=%02X %02X %02X %02X", ch + 1, tag_slot[ch].info.uid_len,
                              tag_slot[ch].info.uid[0], tag_slot[ch].info.uid[1], tag_slot[ch].info.uid[2],
                              tag_slot[ch].info.uid[3]);
                        tag_save(ch, 0xFF);
                    }
                }
            }
            tag_spools[ch].misses = 0;
        }
    } else if (ret == 1) {
        if (moved)
            tag_spools[ch].misses++;
    }
}

uint8_t tag_data(uint8_t ch, uint8_t *out)
{
    if (ch >= CHANNELS || !tag_spools[ch].valid)
        return 0;
    memcpy(out, tag_spools[ch].tag.data, 40);
    return 40;
}

uint8_t tag_percent(uint8_t ch)
{
    if (ch < CHANNELS && tag_spools[ch].valid)
        return tag_spools[ch].percent;
    return 0xFF;
}

/* The tag's life count is used up. */
uint8_t tag_worn_out(uint8_t ch)
{
    if (ch < CHANNELS && tag_spools[ch].valid && tag_spools[ch].tag.info.uid_len == UID_CREALITY)
        return tag_spools[ch].tag.life == 0;
    return 0;
}

uint8_t tag_is_creality(uint8_t ch)
{
    if (ch < CHANNELS && tag_spools[ch].valid)
        return tag_spools[ch].tag.info.uid_len == UID_CREALITY;
    return 0;
}

uint8_t tag_is_tracked(uint8_t ch)
{
    if (ch < CHANNELS && tag_spools[ch].valid && tag_spools[ch].tag.info.uid_len == UID_CREALITY)
        return tag_spools[ch].state == TRACK_ON;
    return 0;
}
