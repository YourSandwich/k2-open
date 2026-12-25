/* cfs0 app: the per-channel test: each slot's spool turned until its tag lies before the reader, then so many rounds in
 * which every tag is moved in, read and moved out again, tallied per channel on the display and in a table. */
#include "app_l3up.h"

#define SLOT_BACK 1
#define MOVE_SPEED 100
#define FIND_MS 6000
#define LEAVE_MS 2000
#define ASIDE_MS 800
#define PAST_MS 250
#define READ_TRIES 5
#define TEST_TRIES 2
#define FAILS_ALLOWED 2
#define SHOWN_WRAP 100
#define TABLE_TEXT 256

enum { TRY_PASSED, TRY_NO_TAG, TRY_NOT_READ };

/* A reader's two antennas lie side by side. Once the reading has changed, a tag still there after 2 s, or one that comes
 * within them, is taken for the neighbour's, which moves aside. */
int filament_reset_pos(struct ch_test *test, uint8_t slot)
{
    uint8_t neighbour = (uint8_t)(slot + (slot & 1 ? -1 : 1));

    if (test->place[slot] != CH_MOVED_ASIDE) {
        if (!slot_back_until_tag(test, !tag_at_reader(slot), slot, FIND_MS))
            return test->place[slot] = CH_STUCK;
        int there = tag_at_reader(slot);
        int moved = slot_back_until_tag(test, !there, slot, LEAVE_MS);
        if (there ? !moved : moved) {
            slot_output_set(neighbour, SLOT_BACK, MOVE_SPEED);
            rt_thread_mdelay(ASIDE_MS);
            slot_output_restore(neighbour);
            test->place[neighbour] = CH_MOVED_ASIDE;
        }
    }
    if (!tag_at_reader(slot))
        slot_back_until_tag(test, 1, slot, FIND_MS);
    if (!slot_back_past_tag(test, slot, ASIDE_MS))
        return 0;
    test->place[slot] = CH_READY;
    rt_kprintf("[%d] %s: ch: %d ready !\n", rt_tick_get(), __func__, slot);
    return 1;
}

int slot_tag_read_aging(uint8_t slot)
{
    return rfid_tag_read_aging(g_test_readers.reader[slot], g_test_readers.antenna[slot], READ_TRIES) == 0;
}

void slot_tag_print(uint8_t slot)
{
    tag_text_print(g_test_readers.reader[slot], g_test_readers.antenna[slot]);
}

void ch_test_print(const struct ch_test *test)
{
    char table[TABLE_TEXT] = {0};
    int to_uart = prints_to_uart();

    rt_kprintf("==============================\n");
    if (to_uart)
        printf("==============================\n");
    rt_sprintf(table,
               "ch\tcount\tpass\tfail\t\n 1\t%d\t\t\t%d\t\t\t  %d\t\t\t\n 2\t%d\t\t\t%d\t\t\t  %d\t\t\t\n"
               " 3\t%d\t\t\t%d\t\t\t  %d\t\t\t\n 4\t%d\t\t\t%d\t\t\t  %d\t\t\t\n",
               test->count[0], test->pass[0], test->fail[0], test->count[1], test->pass[1], test->fail[1],
               test->count[2], test->pass[2], test->fail[2], test->count[3], test->pass[3], test->fail[3]);
    rt_kprintf(table);
    if (to_uart)
        printf(table);
    rt_kprintf("==============================\n");
    if (to_uart)
        printf("==============================\n");
}

int ch_test_try(struct ch_test *test, uint8_t slot)
{
    int result = TRY_PASSED;
    uint32_t begin = rt_tick_get();

    if (!try_to_move_2(test, 1, slot, FIND_MS)) {
        PRINT_AS_SET("try to move into reader timeout\n");
        return TRY_NO_TAG;
    }
    if (!slot_tag_read_aging(slot)) {
        PRINT_AS_SET("read RFID message failed\n");
        result = TRY_NOT_READ;
    }
    slot_tag_print(slot);
    uint32_t read = rt_tick_get();
    if (!slot_back_until_tag(test, 0, slot, LEAVE_MS))
        PRINT_AS_SET("try to move out reader timeout\n");
    uint32_t in_area = rt_tick_get() - read;
    uint32_t circle = result == TRY_PASSED ? rt_tick_get() - begin : 0;
    PRINT_AS_SET("ch = %d, in reader area time = %d ms, circle time = %d ms\n", slot, in_area, circle);
    slot_back_past_tag(test, slot, PAST_MS);
    return result;
}

/* One round over the slots, two tries each. After the last round the result stays on the display for good, all_ok
 * with no more than two fails a slot. */
void ch_test_round(struct ch_test *test, uint32_t rounds)
{
    test->all_ok = 1;
    for (uint8_t slot = 0; slot < CFS_SLOTS; slot++) {
        uint8_t tries = 0;
        while (tries < TEST_TRIES && ch_test_try(test, slot))
            tries++;
        test->count[slot]++;
        if (tries < TEST_TRIES)
            test->pass[slot]++;
        else
            test->fail[slot]++;
        lcd_slot_digit_put((uint8_t)(slot + 1), 0);
        lcd_pair_right_show((int32_t)(test->pass[slot] % SHOWN_WRAP));
        lcd_pair_left_show((int32_t)(test->fail[slot] % SHOWN_WRAP));
    }
    ch_test_print(test);
    if (test->count[CFS_SLOTS - 1] < rounds)
        return;
    for (uint8_t slot = 0; slot < CFS_SLOTS; slot++)
        test->all_ok &= test->fail[slot] <= FAILS_ALLOWED;
    for (;;) {
        standard_mode_switch_poll();
        ch_test_page_show(test);
    }
}

static int ch_all_placed(const struct ch_test *test)
{
    int all = 1;

    for (uint8_t slot = 0; slot < CFS_SLOTS; slot++)
        all &= test->place[slot] == CH_READY || test->place[slot] == CH_STUCK;
    return all;
}

void ch_test_run(uint32_t rounds)
{
    struct ch_test *test = &g_ch_test;

    lcd_screen_reset();
    do {
        for (uint8_t slot = 0; slot < CFS_SLOTS; slot++)
            if (test->place[slot] != CH_READY)
                filament_reset_pos(test, slot);
    } while (!ch_all_placed(test));
    for (;;) {
        ch_test_round(test, rounds);
        for (uint8_t slot = 0; slot < CFS_SLOTS; slot++)
            if (tag_at_reader(slot))
                filament_reset_pos(test, slot);
    }
}
