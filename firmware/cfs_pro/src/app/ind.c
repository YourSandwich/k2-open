/* CFS Pro main board: the thread of the four slot lamps, which are drawn on the screen, 0x0800c5a0-0x0800cadd of
 * cfs6_236. GPLv3. */
#include "box.h"
#include "screen.h"

#define WHITE 0xFFFF
#define RED 0xF800
#define GREEN 0x07E0

enum { SHOWS_NOTHING, SHOWS_IDLE, SHOWS_ERROR, SHOWS_PRELOAD, SHOWS_MOVE, SHOWS_FEED };

extern uint8_t test_result;
uint8_t test_mode_get(void);
int tick_elapsed(uint32_t now, uint32_t since, uint32_t ticks);

static uint8_t ind_loaded;
static uint8_t ind_shows;
static uint8_t ind_test;
static struct rt_thread ind_thread;
static uint8_t ind_thread_stack[1024];

void ind_nothing(void)
{
}
void ind_all(uint16_t colour)
{
    for (uint8_t i = 0; i < SLOTS; i++)
        screen_lamp(i, colour);
}

void ind_open(uint8_t slots, uint32_t colour)
{
    for (uint8_t i = 0; i < SLOTS; i++) {
        if (slots >> i & 1)
            screen_lamp(i, colour);
        else
            screen_lamp(i, 0);
    }
}

void ind_open_loaded(void)
{
    uint8_t slots = box_loaded_get();

    for (uint8_t i = 0; i < SLOTS; i++) {
        if (slots >> i & 1)
            screen_lamp(i, WHITE);
        else
            screen_lamp(i, 0);
    }
}

void ind_blink(uint8_t slots, uint32_t colour)
{
    for (uint8_t i = 0; i < SLOTS; i++) {
        if (slots >> i & 1)
            screen_lamp(i, colour);
    }
    rt_thread_mdelay(500);
    for (uint8_t i = 0; i < SLOTS; i++) {
        if (slots >> i & 1)
            screen_lamp(i, 0);
    }
    rt_thread_mdelay(500);
}

void ind_water(uint32_t colour)
{
    for (uint8_t i = 0; i < SLOTS; i++) {
        ind_all(0);
        screen_lamp(i, colour);
        rt_thread_mdelay(500);
    }
    ind_all(0);
    rt_thread_mdelay(500);
}

static int ind(int argc, char **argv)
{
    uint32_t colour, count;

    if (argc > 1) {
        if (strcmp(argv[1], "enter") == 0) {
            ind_test = 1;
            return 0;
        }
        if (strcmp(argv[1], "exit") == 0) {
            ind_test = 0;
            return 0;
        }
        if (strcmp(argv[1], "screen") == 0) {
            screen_breath_test();
            return 0;
        }
        if (strcmp(argv[1], "open") == 0) {
            colour = atoi(argv[2]);
            count = atoi(argv[3]);
            log_printf(0, "open color=0x%x ch_mask=%02x\n", colour, count);
            ind_open(count, colour);
            return 0;
        }
        if (strcmp(argv[1], "blink") == 0) {
            colour = atoi(argv[2]);
            count = atoi(argv[3]);
            log_printf(0, "blink color=0x%x,cnt=%d\n", colour, count);
            while (count--)
                ind_blink(0xF, colour);
            return 0;
        }
        if (strcmp(argv[1], "water") == 0) {
            colour = atoi(argv[2]);
            count = atoi(argv[3]);
            log_printf(0, "water flow color=0x%x,cnt=%d\n", colour, count);
            while (count--)
                ind_water(colour);
            return 0;
        }
        if (strcmp(argv[1], "breath") == 0) {
            colour = atoi(argv[2]);
            count = atoi(argv[3]);
            log_printf(0, "breath type=%d(0-green,1-red),cnt=%d\n", colour, count);
            while (count--)
                screen_lamp_breathe(0xF, colour);
            return 0;
        }
    }
    log_printf(0, "Usage: \n");
    log_printf(0, "ind <enter>  --Start test, cancel normal operation\n");
    log_printf(0, "ind <exit> --Exit the test and return to normal mode.\n");
    log_printf(0, "ind <open> <color> <ch_mask>--Turn on the lamp of the specified color\n");
    log_printf(0, "ind <blink> <color> <cnt> --The color lights flashed for <cnt> cycles\n");
    log_printf(0, "ind <water> <color> <cnt> --Color lights, water flow lights for <cnt> cycles\n");
    log_printf(0, "ind <breath> <col_type:0/1> <cnt> --Color light breathing for n rounds\n");
    log_printf(0, "ind <screen> --Screen breathing on and off.\n");
    log_printf(0, "COLOR RED:65280,GREEN:16711680,BLUE:255,WHITE:16777215,BLACK:0\n");
    return 0;
}
CONSOLE_COMMAND(ind, "ind [enter/exit/open/blink/water/breath/screen]");

static void ind_double_blink(uint8_t slots, uint16_t colour);

static void ind_thread_entry(void *arg)
{
    rt_tick_t drawn;
    uint8_t test, slot, slots;

    LOG_D("IND", "%s tick=%d", __func__, rt_tick_get());
    rt_thread_mdelay(100);
    screen_home_start();
    drawn = rt_tick_get();
    for (;;) {
        if (ind_test) {
            rt_thread_mdelay(100);
            continue;
        }
        test = test_mode_get();
        if (test) {
            if (screen_in_use(test)) {
                rt_thread_mdelay(100);
                continue;
            }
            if (test_result == 1) {
                ind_all(GREEN);
                rt_thread_mdelay(1000);
            } else if (test_result == 2) {
                ind_all(RED);
                rt_thread_mdelay(1000);
            } else {
                ind_all(RED);
                rt_thread_mdelay(500);
                ind_all(0);
                rt_thread_mdelay(500);
                ind_all(WHITE);
                rt_thread_mdelay(500);
                ind_all(0);
                rt_thread_mdelay(500);
            }
            if (test != 12) {
                rt_thread_mdelay(10);
                continue;
            }
        }
        screen_nothing();
        if (tick_elapsed(rt_tick_get(), drawn, rt_tick_from_millisecond(1000))) {
            drawn = rt_tick_get();
            screen_home_draw();
        }
        rt_thread_mdelay(10);
        if (box_online_get()) {
            switch (box_mode_get()) {
            case BOX_IDLE:
                slots = box_loaded_get();
                if (slots == 0) {
                    ind_loaded = 0;
                    ind_water(WHITE);
                    ind_shows = SHOWS_IDLE;
                } else {
                    if (ind_loaded != slots || ind_shows != SHOWS_IDLE) {
                        ind_loaded = slots;
                        ind_open(slots, WHITE);
                    }
                    ind_shows = SHOWS_IDLE;
                    rt_thread_mdelay(10);
                }
                break;
            case BOX_PRELOAD:
                ind_shows = SHOWS_PRELOAD;
                slot = box_preload_slot_get();
                if (slot < SLOTS) {
                    ind_open_loaded();
                    screen_lamp_breathe(1 << slot, 0);
                }
                break;
            case BOX_MOVE:
                ind_shows = SHOWS_MOVE;
                slot = box_feed_slot_get();
                if (slot < SLOTS) {
                    ind_open_loaded();
                    screen_lamp_breathe(1 << slot, 0);
                }
                break;
            case BOX_ERROR:
                ind_shows = SHOWS_ERROR;
                slot = box_error_slot();
                if (slot < SLOTS) {
                    ind_open_loaded();
                    ind_blink(1 << slot, RED);
                }
                break;
            case BOX_FEED:
                ind_shows = SHOWS_FEED;
                slot = box_feed_slot_get();
                if (slot < SLOTS) {
                    ind_open_loaded();
                    if ((box_loaded_get() >> slot & 1) == 0)
                        ind_double_blink(1 << slot, WHITE);
                    else
                        screen_lamp_breathe(1 << slot, 0);
                }
                break;
            default:
                rt_thread_mdelay(100);
                break;
            }
        } else {
            ind_shows = SHOWS_NOTHING;
            ind_water(RED);
        }
    }
}

static void ind_double_blink(uint8_t slots, uint16_t colour)
{
    uint8_t count = 3;

    LOG_D("IND", "%s ch_mask=%x,color=%x", __func__, slots, colour);
    while (--count) {
        for (uint8_t i = 0; i < SLOTS; i++) {
            if (slots >> i & 1)
                screen_lamp(i, colour);
        }
        rt_thread_mdelay(200);
        for (uint8_t i = 0; i < SLOTS; i++) {
            if (slots >> i & 1)
                screen_lamp(i, 0);
        }
        rt_thread_mdelay(200);
    }
    rt_thread_mdelay(800);
}

void ind_thread_init(void)
{
    screen_breath_init();
    rt_thread_init(&ind_thread, "ind", ind_thread_entry, NULL, ind_thread_stack, sizeof(ind_thread_stack), 7, 10);
    rt_thread_startup(&ind_thread);
}
