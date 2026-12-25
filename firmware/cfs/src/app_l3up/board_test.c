/* cfs0 app: the main board's test (main_pcb_test_mode): EEPROM, hub motor, feeders, pins, climate sensor, wheel and
 * readers, each failure with the pins to look at, then a line of JSON with every result, for the test bench; the mother
 * board's test, the like of it without results kept; and the readers' endurance and batch tests. */
#include "app_l3up.h"

#define HUB_DIRECTIONS 2
#define HUB_SPIN_MS 1000
#define RFID_FIND_TRIES 5
#define RFID_FIND_MS 20
#define RFID_READ_TRIES 5
#define RFID_NO_CARD 1
#define RFID_NOT_READ 2
#define REPORTS 3
#define REPORT_MS 500
#define UID_TEXT 32
#define RUN_REST_MS 20
#define RUN_REPORT_MS 2000
#define BATCH_START_MS 500
#define BATCH_REST_MS 20
#define BATCH_TAGS 100
#define BATCH_FAILS_ALLOWED 2
#define BATCH_VERDICTS 5

enum { TAG_ABSENT, TAG_GOOD, TAG_BAD };

uint8_t board_rfid_check(uint8_t reader)
{
    for (uint8_t i = 0; i < RFID_FIND_TRIES; i++) {
        rt_thread_mdelay(RFID_FIND_MS);
        if (rfid_tag_find(reader, 0) == 0)
            return rfid_tag_read(reader, 0, RFID_READ_TRIES) ? RFID_NOT_READ : 0;
    }
    rt_kprintf("ID %d, no card detected. ", reader);
    return RFID_NO_CARD;
}

void board_test_report(void)
{
    char uid[UID_TEXT];
    const uint8_t *results = (const uint8_t *)&g_board_test;
    uint32_t w0 = DEVICE_UID[0], w1 = DEVICE_UID[1], w2 = DEVICE_UID[2];

    sprintf(uid, "%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x", w0 & 0xff, w0 >> 8 & 0xff, w0 >> 16 & 0xff,
            w0 >> 24, w1 & 0xff, w1 >> 8 & 0xff, w1 >> 16 & 0xff, w1 >> 24, w2 & 0xff, w2 >> 8 & 0xff,
            w2 >> 16 & 0xff, w2 >> 24);
    g_slot_sel.to_uart = 1;
    PRINT_BOTH("{");
    for (uint8_t i = 0; i < BOARD_TESTS; i++)
        PRINT_BOTH("\"%s\": %d, ", g_board_test_names[i], results[i]);
    PRINT_BOTH("\"uuid\": \"%s\"", uid);
    PRINT_BOTH("}\r\n");
    g_slot_sel.to_uart = 0;
}

static void error_print(void)
{
    rt_kprintf("========ERROR========\n");
}

static void hub_test(void)
{
    for (uint8_t dir = 0; dir < HUB_DIRECTIONS; dir++) {
        if (hub_spin_check(dir, HUB_SPIN_MS)) {
            error_print();
            rt_kprintf("FG1:PE11\n");
            rt_kprintf("PWM:PE13\n");
            g_board_test.hub = 0;
        }
        if (hub_brake_test()) {
            error_print();
            rt_kprintf("BRAK:PE4\n");
            g_board_test.hub = 0;
        }
    }
    hub_stop();
}

static void readers_test(void)
{
    uint8_t errors = 0;

    for (uint8_t reader = 0; reader < BOARD_READERS; reader++) {
        rt_kprintf("rfid %d: ", reader);
        uint8_t error = board_rfid_check(reader);
        gpio_result_print(error);
        g_board_test.rfid[reader] = error == 0;
        errors = (uint8_t)(errors + error);
    }
    rt_kprintf("========== RFID TEST: %s ==========\n\n", errors ? "NG !!!" : "OK");
}

void main_pcb_test_mode(void)
{
    rt_kprintf("%s v1.3\n", __func__);
    box_halt();
    __aeabi_memset(&g_board_test, sizeof g_board_test, 1);
    rt_kprintf("============EEPROM test============\n");
    if (g_init_flags.eeprom) {
        g_board_test.eeprom = 0;
        error_print();
        rt_kprintf("EEPROM_SCL:PE5\n");
        rt_kprintf("EEPROM_SDA:PE6\n");
    }
    rt_kprintf("============BLDC test============\n");
    rt_kprintf("Look at the BLDC\n");
    hub_test();
    rt_kprintf("============BDC test============\n");
    bdc_detect();
    rt_kprintf("============gpio test============\n");
    gpio_test();
    rt_kprintf("============Temp Hum test============\n");
    if (g_init_flags.aht10) {
        error_print();
        rt_kprintf("AHT30_SCL_3V:PC11\n");
        rt_kprintf("AHT30_SDA_3V:PC12\n");
        g_board_test.climate = 0;
    }
    rt_kprintf("============Odometer Magnetic test============\n");
    if (g_init_flags.wheel) {
        error_print();
        rt_kprintf("SPI_CS:PB12\n");
        rt_kprintf("SPI_CK:PB13\n");
        rt_kprintf("SPI_MISO:PB14\n");
        rt_kprintf("SPI_MOSI:PB15\n");
        g_board_test.wheel = 0;
    }
    rt_kprintf("========== RFID TEST ==========\n");
    readers_test();
    rt_kprintf("=====================FINISH TEST=====================\n");
    for (uint8_t i = 0; i < REPORTS; i++) {
        board_test_report();
        rt_thread_mdelay(REPORT_MS);
    }
}

int test_tag_read(uint8_t reader)
{
    if (rfid_tag_find(reader, 0))
        return TAG_ABSENT;
    return rfid_tag_read_test(reader, 0, 1) ? TAG_BAD : TAG_GOOD;
}

struct reader_counts {
    int found[BOARD_READERS];
    int tests[BOARD_READERS];
    int good[BOARD_READERS];
    int bad[BOARD_READERS];
};

static void count_print(int to_uart, const char *format, int n)
{
    rt_kprintf(format, n);
    if (to_uart)
        printf(format, n);
}

static void counts_print(const struct reader_counts *c, uint8_t reader)
{
    int to_uart = prints_to_uart();

    count_print(to_uart, "=====================\n", 0);
    count_print(to_uart, "RFID reader id: %d \n", reader);
    count_print(to_uart, "test count: %d, ", c->tests[reader]);
    count_print(to_uart, "card found count: %d, ", c->found[reader]);
    count_print(to_uart, "card found fail: %d\n", c->tests[reader] - c->found[reader]);
    count_print(to_uart, "read pass count: %d, ", c->good[reader]);
    count_print(to_uart, "read fail count: %d\n", c->bad[reader]);
    count_print(to_uart, "=====================\n", 0);
}

/* So many rounds over both readers, a test counted only when a tag is there, then the counts for good. */
void rfid_test_run(int rounds)
{
    struct reader_counts counts = {0};

    while (rounds--) {
        for (uint8_t reader = 0; reader < BOARD_READERS; reader++) {
            if (rfid_tag_find(reader, 0) == 0) {
                int result = test_tag_read(reader);
                if (result == TAG_GOOD) {
                    counts.found[reader]++;
                    counts.good[reader]++;
                } else if (result == TAG_BAD) {
                    counts.found[reader]++;
                    counts.bad[reader]++;
                }
                counts.tests[reader]++;
                rt_thread_mdelay(RUN_REST_MS);
            }
            counts_print(&counts, reader);
        }
    }
    for (;;) {
        for (uint8_t reader = 0; reader < BOARD_READERS; reader++)
            counts_print(&counts, reader);
        rt_thread_mdelay(RUN_REPORT_MS);
    }
}

static uint8_t reader_with_tag(void)
{
    for (;;)
        for (uint8_t reader = 0; reader < BOARD_READERS; reader++)
            if (rfid_tag_find(reader, 0) == 0)
                return reader;
}

/* The first reader a tag comes to reads 100 tags: OK with at most two not found and two not read. */
void rfid_batch_test(void)
{
    uint32_t tests = 0, found = 0, good = 0, bad = 0;

    rt_thread_mdelay(BATCH_START_MS);
    rfid_reader_start(0);
    rfid_reader_start(1);
    led_set(LED_CHASE_RED, 0);
    uint8_t reader = reader_with_tag();
    for (;;) {
        int result = test_tag_read(reader);
        if (result == TAG_GOOD) {
            good++;
            found++;
        } else if (result == TAG_BAD) {
            found++;
            bad++;
        }
        tests++;
        rt_thread_mdelay(BATCH_REST_MS);
        if (tests - found > BATCH_FAILS_ALLOWED || found >= BATCH_TAGS)
            break;
        rt_kprintf("=====================\n");
        rt_kprintf("all count: %d\n", tests);
        rt_kprintf("card found count: %d\n", found);
        rt_kprintf("read pass count: %d\n", good);
        rt_kprintf("read fail count: %d\n", bad);
        rt_kprintf("=====================\n");
    }
    int passed = tests - found <= BATCH_FAILS_ALLOWED && bad <= BATCH_FAILS_ALLOWED;
    PRINT_BOTH("test count: %d, ", tests);
    PRINT_BOTH("card found count: %d, ", found);
    PRINT_BOTH("read pass count: %d, ", good);
    PRINT_BOTH("read fail count: %d\n", bad);
    led_set(passed ? LED_CHASE_RED : LED_ALL_RED, 0);
    for (uint8_t i = 0; i < BATCH_VERDICTS; i++) {
        if (passed)
            PRINT_BOTH("OK \n");
        else
            PRINT_BOTH("NG \n");
    }
    for (;;)
        ;
}

static void pins_error_print(const char *first, const char *second)
{
    PRINT_BOTH("========ERROR========\n");
    PRINT_BOTH(first);
    if (second)
        PRINT_BOTH(second);
}

void mother_board_test(void)
{
    PRINT_BOTH("==================MOTHER BOARD test==================\n");
    if (g_init_flags.eeprom)
        pins_error_print("EEPROM_SCL:PE5\n", "EEPROM_SDA:PE6\n");
    if (g_init_flags.rfid[0])
        pins_error_print("SCL2:PB8\n", "SDA2:PB9\n");
    if (g_init_flags.rfid[1])
        pins_error_print("SCL1:PB10\n", "SDA1:PB11\n");
    feeders_voltage_test();
    PRINT_BOTH("Look at the BLDC\n");
    for (uint8_t dir = 0; dir < HUB_DIRECTIONS; dir++) {
        if (hub_spin_check(dir, HUB_SPIN_MS))
            pins_error_print("FG1:PE11\n", "PWM:PE13\n");
        if (hub_brake_test())
            pins_error_print("BRAK:PE4\n", NULL);
    }
    hub_stop();
    io_pin_test();
    if (g_init_flags.aht10)
        pins_error_print("AHT30_SCL_3V:PC11\n", "AHT30_SDA_3V:PC12\n");
    if (g_init_flags.wheel) {
        pins_error_print("SPI_CS:PB12\n", "SPI_CK:PB13\n");
        PRINT_BOTH("SPI_MISO:PB14\n");
        PRINT_BOTH("SPI_MOSI:PB15\n");
    }
    PRINT_BOTH("=====================FINISH TEST=====================\n");
}
