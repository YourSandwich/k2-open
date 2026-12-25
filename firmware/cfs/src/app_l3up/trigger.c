/* cfs0 app: detectors that fire when a slot's input or its hub input read alike so many times in a row: a set for
 * feeding and one for the board tests, each set back to its start at once, and one for the aging tests. */
#include "app_l3up.h"

#define TRIGGER_RESET 1
#define TRIGGER_COUNT 10

/* Clears the detector's counts on a reset or when it is asked with another count than before; 1 for a reset. */
static int trigger_begin(uint32_t *counts, uint16_t *last, uint8_t mode, uint16_t count)
{
    if (mode == TRIGGER_RESET || (count != *last && *last != 0))
        for (uint8_t i = 0; i < CFS_SLOTS; i++)
            counts[i] = 0;
    if (mode == TRIGGER_RESET)
        return 1;
    *last = count;
    return 0;
}

/* ch is not bounded, as in stock (notes/issues/cfs_firmware.md). */
static int trigger_count(uint32_t *counts, uint8_t ch, uint16_t count, int hit)
{
    if (!hit) {
        counts[ch] = 0;
        return 0;
    }
    if (++counts[ch] < count)
        return 0;
    counts[ch] = 0;
    return 1;
}

int slot_high_trigger(uint8_t ch, uint8_t mode, uint16_t count)
{
    uint32_t *counts = g_trigger_counts[TRIGGER_SLOT_HIGH];

    if (trigger_begin(counts, &g_trigger_last[TRIGGER_SLOT_HIGH], mode, count))
        return 0;
    return trigger_count(counts, ch, count, input_read(ch) != 0);
}

int slot_low_trigger(uint8_t ch, uint8_t mode, uint16_t count)
{
    uint32_t *counts = g_trigger_counts[TRIGGER_SLOT_LOW];

    if (trigger_begin(counts, &g_trigger_last[TRIGGER_SLOT_LOW], mode, count))
        return 0;
    return trigger_count(counts, ch, count, input_read(ch) == 0);
}

int hub_high_trigger(uint8_t ch, uint8_t mode, uint16_t count)
{
    uint32_t *counts = g_trigger_counts[TRIGGER_HUB_HIGH];

    if (trigger_begin(counts, &g_trigger_last[TRIGGER_HUB_HIGH], mode, count))
        return 0;
    return trigger_count(counts, ch, count, hub_input_read(ch) != 0);
}

int hub_low_trigger(uint8_t ch, uint8_t mode, uint16_t count)
{
    uint32_t *counts = g_trigger_counts[TRIGGER_HUB_LOW];

    if (trigger_begin(counts, &g_trigger_last[TRIGGER_HUB_LOW], mode, count))
        return 0;
    return trigger_count(counts, ch, count, hub_input_read(ch) == 0);
}

int test_slot_high_trigger(uint8_t ch, uint8_t mode, uint16_t count)
{
    uint32_t *counts = g_test_trigger_counts[TRIGGER_SLOT_HIGH];

    if (trigger_begin(counts, &g_test_state.trigger_last[TRIGGER_SLOT_HIGH], mode, count))
        return 0;
    return trigger_count(counts, ch, count, input_read(ch) != 0);
}

int test_slot_low_trigger(uint8_t ch, uint8_t mode, uint16_t count)
{
    uint32_t *counts = g_test_trigger_counts[TRIGGER_SLOT_LOW];

    if (trigger_begin(counts, &g_test_state.trigger_last[TRIGGER_SLOT_LOW], mode, count))
        return 0;
    return trigger_count(counts, ch, count, input_read(ch) == 0);
}

int test_hub_high_trigger(uint8_t ch, uint8_t mode, uint16_t count)
{
    uint32_t *counts = g_test_trigger_counts[TRIGGER_HUB_HIGH];

    if (trigger_begin(counts, &g_test_state.trigger_last[TRIGGER_HUB_HIGH], mode, count))
        return 0;
    return trigger_count(counts, ch, count, hub_input_read(ch) != 0);
}

int test_hub_low_trigger(uint8_t ch, uint8_t mode, uint16_t count)
{
    uint32_t *counts = g_test_trigger_counts[TRIGGER_HUB_LOW];

    if (trigger_begin(counts, &g_test_state.trigger_last[TRIGGER_HUB_LOW], mode, count))
        return 0;
    return trigger_count(counts, ch, count, hub_input_read(ch) == 0);
}

int aging_slot_high_trigger(uint8_t ch, uint8_t mode, uint16_t count)
{
    uint32_t *counts = g_aging_trigger_counts[TRIGGER_SLOT_HIGH];

    if (trigger_begin(counts, &g_aging_trigger_last[TRIGGER_SLOT_HIGH], mode, count))
        return 0;
    return trigger_count(counts, ch, count, input_read(ch) != 0);
}

int aging_slot_low_trigger(uint8_t ch, uint8_t mode, uint16_t count)
{
    uint32_t *counts = g_aging_trigger_counts[TRIGGER_SLOT_LOW];

    if (trigger_begin(counts, &g_aging_trigger_last[TRIGGER_SLOT_LOW], mode, count))
        return 0;
    return trigger_count(counts, ch, count, input_read(ch) == 0);
}

int aging_hub_high_trigger(uint8_t ch, uint8_t mode, uint16_t count)
{
    uint32_t *counts = g_aging_trigger_counts[TRIGGER_HUB_HIGH];

    if (trigger_begin(counts, &g_aging_trigger_last[TRIGGER_HUB_HIGH], mode, count))
        return 0;
    return trigger_count(counts, ch, count, hub_input_read(ch) != 0);
}

int aging_hub_low_trigger(uint8_t ch, uint8_t mode, uint16_t count)
{
    uint32_t *counts = g_aging_trigger_counts[TRIGGER_HUB_LOW];

    if (trigger_begin(counts, &g_aging_trigger_last[TRIGGER_HUB_LOW], mode, count))
        return 0;
    return trigger_count(counts, ch, count, hub_input_read(ch) == 0);
}

void trigger_detectors_reset_a(void)
{
    slot_high_trigger(0, TRIGGER_RESET, TRIGGER_COUNT);
    slot_low_trigger(0, TRIGGER_RESET, TRIGGER_COUNT);
    hub_high_trigger(0, TRIGGER_RESET, TRIGGER_COUNT);
    hub_low_trigger(0, TRIGGER_RESET, TRIGGER_COUNT);
}

void trigger_detectors_reset_b(void)
{
    test_slot_high_trigger(0, TRIGGER_RESET, TRIGGER_COUNT);
    test_slot_low_trigger(0, TRIGGER_RESET, TRIGGER_COUNT);
    test_hub_high_trigger(0, TRIGGER_RESET, TRIGGER_COUNT);
    test_hub_low_trigger(0, TRIGGER_RESET, TRIGGER_COUNT);
}
