/* CFS Pro main board: what the screen shows while the box works, its slot lamps and the breathing of its backlight,
 * 0x08017a58-0x08017d87 of cfs6_236. GPLv3. */
#include "app.h"
#include "bus.h"
#include "lcd.h"
#include "screen.h"

#define BREATH_STEPS 10
#define ORANGE 0xfc64

struct air {
    uint16_t minutes;
    uint8_t temperature;
    uint8_t humidity;
    uint8_t minutes_changed;
    uint8_t air_changed;
    uint16_t at_06;
};
enum breath { BREATH_OFF, BREATH_DIM, BREATH_DARK, BREATH_LIGHT };

static uint16_t swirl_colour;
static uint16_t hot_colour;
static uint8_t is_lamps_changed;
static struct air air[HEAT_CHAMBERS];
static uint8_t breath;
static struct rt_timer breath_timer;
static uint8_t breath_step = BREATH_STEPS;

static const uint16_t red_steps[BREATH_STEPS] = {0x0000, 0x1800, 0x3000, 0x4800, 0x6000,
                                                 0x7800, 0x9000, 0xa800, 0xc800, 0xe000};
static const uint16_t white_steps[BREATH_STEPS] = {0x0000, 0x18c3, 0x3186, 0x4a49, 0x632c,
                                                   0x7bef, 0x94b2, 0xad75, 0xce59, 0xe71c};
static const uint8_t backlight_steps[BREATH_STEPS] = {0, 10, 20, 30, 35, 40, 50, 60, 70, 100};

static void screen_draw_air(void)
{
    for (uint8_t ch = 0; ch < HEAT_CHAMBERS; ch++) {
        if (air[ch].air_changed) {
            rt_enter_critical();
            uint8_t temperature = air[ch].temperature;
            uint8_t humidity = air[ch].humidity;
            air[ch].air_changed = 0;
            rt_exit_critical();
            lcd_show_air(ch, temperature, humidity);
        }
        if (air[ch].minutes_changed) {
            rt_enter_critical();
            uint16_t minutes = air[ch].minutes;
            air[ch].minutes_changed = 0;
            rt_exit_critical();
            lcd_show_minutes(ch, minutes);
        }
    }
}

static void screen_draw_address(void)
{
    uint8_t address = bus_address();
    if (address == 0 || address > SLOTS) {
        address = 0;
    }
    lcd_show_address(address);
}

static void screen_draw_lamps(void)
{
    rt_enter_critical();
    uint16_t hot = hot_colour;
    uint16_t swirl = swirl_colour;
    is_lamps_changed = 0;
    rt_exit_critical();
    lcd_show_hot(hot);
    lcd_show_swirl(swirl);
}

static void screen_breath(void *parameter)
{
    if (breath == BREATH_DIM) {
        if (breath_step) {
            breath_step--;
            if (breath_step >= BREATH_STEPS) {
                breath_step = BREATH_STEPS - 1;
            }
            lcd_backlight(backlight_steps[breath_step]);
        } else {
            lcd_backlight(0);
            breath = BREATH_DARK;
            breath_step = 0;
        }
    } else if (breath == BREATH_DARK) {
        if (++breath_step > 2) {
            breath = BREATH_LIGHT;
            breath_step = 0;
        }
    } else if (breath == BREATH_LIGHT) {
        if (++breath_step >= BREATH_STEPS) {
            breath = BREATH_OFF;
        } else {
            lcd_backlight(backlight_steps[breath_step]);
        }
    } else {
        breath = BREATH_OFF;
        rt_timer_stop(&breath_timer);
    }
}

void screen_lamp(uint8_t slot, uint16_t colour)
{
    lcd_show_lamp(slot % SLOTS, colour);
}

void screen_lamp_breathe(uint8_t slots, uint8_t red)
{
    const uint16_t *steps = white_steps;
    if (red) {
        steps = red_steps;
    }
    for (uint8_t step = 0; step < BREATH_STEPS; step++) {
        for (uint8_t slot = 0; slot < SLOTS; slot++) {
            if (slots >> slot & 1) {
                screen_lamp(slot, steps[step]);
            }
        }
        rt_thread_mdelay(100);
    }
    for (uint8_t step = BREATH_STEPS; step > 0; step--) {
        for (uint8_t slot = 0; slot < SLOTS; slot++) {
            if (slots >> slot & 1) {
                screen_lamp(slot, steps[step - 1]);
            }
        }
        rt_thread_mdelay(100);
    }
}

void screen_breath_init(void)
{
    rt_timer_init(&breath_timer, "screen_breath", screen_breath, RT_NULL, rt_tick_from_millisecond(300),
                  RT_TIMER_FLAG_PERIODIC | RT_TIMER_FLAG_SOFT_TIMER);
}

void screen_home_start(void)
{
    lcd_init();
    for (uint8_t ch = 0; ch < HEAT_CHAMBERS; ch++) {
        memset(&air[ch], 0, sizeof air[ch]);
        air[ch].air_changed = 1;
        air[ch].minutes_changed = 1;
    }
    screen_draw_air();
    screen_draw_address();
    hot_colour = LCD_BLACK;
    swirl_colour = LCD_BLACK;
    is_lamps_changed = 1;
    screen_draw_lamps();
}

void screen_nothing(void)
{
}

void screen_home_draw(void)
{
    screen_draw_address();
    screen_draw_air();
    if (is_lamps_changed) {
        screen_draw_lamps();
    }
}

int screen_in_use(uint8_t test_mode)
{
    return test_mode == 14;
}

void screen_breath_test(void)
{
    breath = BREATH_DIM;
    breath_step = BREATH_STEPS;
    rt_timer_start(&breath_timer);
}

void screen_air(uint8_t ch, uint8_t temperature, uint8_t humidity)
{
    if (ch >= HEAT_CHAMBERS) {
        return;
    }
    rt_enter_critical();
    if (air[ch].temperature != temperature) {
        air[ch].temperature = temperature;
        air[ch].air_changed = 1;
    }
    if (air[ch].humidity != humidity) {
        air[ch].humidity = humidity;
        air[ch].air_changed = 1;
    }
    rt_exit_critical();
}

void screen_minutes(uint8_t ch, uint16_t minutes)
{
    if (ch >= HEAT_CHAMBERS) {
        return;
    }
    rt_enter_critical();
    if (air[ch].minutes != minutes) {
        air[ch].minutes = minutes;
        air[ch].minutes_changed = 1;
    }
    rt_exit_critical();
}

void screen_lamps(uint8_t level, uint8_t drying)
{
    uint16_t hot = level == 2 ? LCD_RED : level ? ORANGE : LCD_BLACK;
    uint16_t swirl = drying ? ORANGE : LCD_BLACK;
    rt_enter_critical();
    if (hot_colour != hot) {
        hot_colour = hot;
        is_lamps_changed = 1;
    }
    if (swirl_colour != swirl) {
        swirl_colour = swirl;
        is_lamps_changed = 1;
    }
    rt_exit_critical();
}
