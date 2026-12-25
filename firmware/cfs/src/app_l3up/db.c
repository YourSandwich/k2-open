/* cfs0 app: the settings database: its tables, load, save, a key's value; its version key check and defaults, the held switch back to the standard mode,
 * which clears the mode key and resets, and the channel test's page that steps every 2000 ticks. */
#include "app_l3up.h"

#define DB_LOADED 1
#define DB_CHECKSUM_WRONG 2
#define DB_KEY_VERSION 5
#define DB_KEY_MODE 6
#define DB_VERSION 0x00010503u
#define MODE_POLL_TICKS 50
#define MODE_HOLD_POLLS 60
#define TEST_PAGE_TICKS 2000
#define TEST_SHOWN_WRAP 100

_Static_assert(sizeof(struct db_image) == 0x10, "the stored image's size, padding included");

const struct db_value db_values[DB_VALUES] = {{&g_db_image.header, sizeof g_db_image.header},
                                            {&g_db_image.version, sizeof g_db_image.version},
                                            {&g_db_image.mode, sizeof g_db_image.mode}};
const struct db_table db_tables[DB_TABLES] = {
    {db_values, DB_VALUES, (uint8_t *)&g_db_image, sizeof g_db_image}};
const struct database database = {db_tables, DB_TABLES};

/* 0 no store of the table's name, 1 loaded, 2 its checksum is wrong. */
int database_load(int table)
{
    g_database.db = &database;
    g_database.nodes[table] = flash_node_find(g_database_stores[table]);
    if (!g_database.nodes[table])
        return 0;
    const struct db_table *t = &g_database.db->tables[table];
    node_read(g_database.nodes[table], 0, t->data, t->size);
    return database_crc_check(t, NULL) ? DB_LOADED : DB_CHECKSUM_WRONG;
}

const void *database_get_value(int key)
{
    uint32_t place;
    int table = db_key_split((uint32_t)key, &place);

    if (table < 0) {
        rt_kprintf("%s: can't find the key: %d \n", __func__, key);
        return NULL;
    }
    return g_database.db->tables[table].values[place].value;
}

void database_set_value(int key, const void *data, uint32_t len)
{
    uint32_t place;
    int table = db_key_split((uint32_t)key, &place);

    if (table < 0) {
        rt_kprintf("%s: can't find the key: %d \n", __func__, key);
        return;
    }
    __aeabi_memcpy(g_database.db->tables[table].values[place].value, data, len);
}

/* Writes a table only when its values no longer match their checksum. */
void database_save(void)
{
    for (uint8_t i = 0; i < DB_TABLES; i++) {
        uint32_t crc;
        const struct db_table *t = &g_database.db->tables[i];
        if (database_crc_check(t, &crc))
            continue;
        struct db_header *header = t->values[0].value;
        header->crc = crc;
        header->size = t->size - sizeof *header;
        node_erase_all(g_database.nodes[i]);
        node_write(g_database.nodes[i], 0, t->data, t->size);
    }
}

void db_defaults_store(void)
{
    uint32_t version = DB_VERSION;
    uint8_t mode = 0;

    database_set_value(DB_KEY_VERSION, &version, sizeof version);
    database_set_value(DB_KEY_MODE, &mode, sizeof mode);
    database_save();
}

void db_key_check(void)
{
    if (database_load(0) != DB_LOADED) {
        rt_kprintf("\033[33m[W/db_key_handler] ");
        rt_kprintf("database checksum error, load default value ...\n");
        rt_kprintf("\033[0m\n");
        db_defaults_store();
        return;
    }
    g_db_key5 = *(const uint32_t *)database_get_value(DB_KEY_VERSION);
    uint32_t version = DB_VERSION;
    if (version != g_db_key5) {
        database_set_value(DB_KEY_VERSION, &version, sizeof version);
        database_save();
    }
}

void standard_mode_switch_poll(void)
{
    if (rt_tick_get() - g_mode_switch.last_tick <= MODE_POLL_TICKS)
        return;
    g_mode_switch.last_tick = rt_tick_get();
    if (buffer_status() != 1) {
        g_mode_switch.held = 0;
        return;
    }
    if (++g_mode_switch.held < MODE_HOLD_POLLS)
        return;
    rt_kprintf("switch to STANDARD_MODE\n");
    uint8_t mode = 0;
    database_set_value(DB_KEY_MODE, &mode, sizeof mode);
    database_save();
    rt_thread_mdelay(10);
    rt_hw_cpu_reset();
}

void ch_test_page_show(const struct ch_test *test)
{
    if (rt_tick_get() - g_mode_switch.page_tick <= TEST_PAGE_TICKS)
        return;
    g_mode_switch.page_tick = rt_tick_get();
    if (++g_mode_switch.page >= CFS_SLOTS)
        g_mode_switch.page = 0;
    lcd_slot_digit_put((uint8_t)(g_mode_switch.page + 1), test->all_ok);
    lcd_pair_right_show((int32_t)(test->pass[g_mode_switch.page] % TEST_SHOWN_WRAP));
    lcd_pair_left_show((int32_t)(test->fail[g_mode_switch.page] % TEST_SHOWN_WRAP));
    ch_test_print(test);
}
