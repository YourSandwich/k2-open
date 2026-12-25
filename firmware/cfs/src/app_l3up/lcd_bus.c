/* cfs0 app: the display on its three-wire bus, bit by bit (chip select, write clock, read clock, data): its RAM written
 * and read, its commands, its start-up; the thread that shows the climate and the box's number; the shell command lcd. */
#include "app_l3up.h"
#include "cfs0.h"

#define RCU_GPIOA RCU_REGIDX_BIT(0x18U, 2U)
#define LCD_BACKLIGHT_PIN 16
#define LCD_CS_PIN 33
#define LCD_READ_PIN 34
#define LCD_WRITE_PIN 35
#define LCD_DATA_PIN 36
#define PIN_MODE_OUTPUT 0
#define PIN_MODE_INPUT_PULLUP 2
#define LCD_CLOCK_US 3
/* What starts a transfer, in the high bits: 3 bits for the RAM's, 4 for a command's. */
#define LCD_WRITE_RAM 0xa0
#define LCD_READ_RAM 0xc0
#define LCD_COMMAND 0x80
#define LCD_START_MS 2
#define LCD_ROUND_MS 1000

void lcd_pins_init(void)
{
    rcu_periph_clock_enable(RCU_GPIOA);
    rt_pin_mode(LCD_CS_PIN, PIN_MODE_OUTPUT);
    rt_pin_mode(LCD_WRITE_PIN, PIN_MODE_OUTPUT);
    rt_pin_mode(LCD_READ_PIN, PIN_MODE_OUTPUT);
    rt_pin_mode(LCD_DATA_PIN, PIN_MODE_OUTPUT);
    rt_pin_write(LCD_CS_PIN, 1);
    rt_pin_write(LCD_WRITE_PIN, 1);
    rt_pin_write(LCD_READ_PIN, 1);
    rt_pin_mode(LCD_BACKLIGHT_PIN, PIN_MODE_OUTPUT);
    rt_pin_write(LCD_BACKLIGHT_PIN, 0);
}

static void lcd_bit(int level)
{
    rt_pin_write(LCD_DATA_PIN, level != 0);
    rt_pin_write(LCD_WRITE_PIN, 0);
    rt_hw_us_delay(LCD_CLOCK_US);
    rt_pin_write(LCD_WRITE_PIN, 1);
}

void lcd_bits_msb(uint8_t bits, uint8_t n)
{
    for (uint8_t i = 0; i < n; i++) {
        lcd_bit(bits & 0x80);
        bits = (uint8_t)(bits << 1);
    }
}

void lcd_bits_lsb(uint16_t bits, uint8_t n)
{
    for (uint8_t i = 0; i < n; i++) {
        lcd_bit(bits & 1);
        bits >>= 1;
    }
}

static void lcd_ram_open(uint8_t direction, uint8_t addr)
{
    rt_pin_write(LCD_CS_PIN, 0);
    lcd_bits_msb(direction, 3);
    lcd_bits_msb((uint8_t)(addr << 2), 6);
}

void lcd_ram_write(uint8_t addr, const uint16_t *data, uint8_t n)
{
    lcd_ram_open(LCD_WRITE_RAM, addr);
    for (uint8_t i = 0; i < n; i++)
        lcd_bits_lsb(data[i], 16);
    rt_pin_write(LCD_CS_PIN, 1);
}

void lcd_command(uint8_t command)
{
    rt_pin_write(LCD_CS_PIN, 0);
    lcd_bits_msb(LCD_COMMAND, 4);
    lcd_bits_msb(command, 8);
    rt_pin_write(LCD_CS_PIN, 1);
}

uint8_t lcd_byte_read(void)
{
    uint8_t byte = 0;

    for (uint8_t i = 0; i < 8; i++) {
        rt_pin_write(LCD_READ_PIN, 0);
        rt_hw_us_delay(LCD_CLOCK_US);
        byte |= (uint8_t)(rt_pin_read(LCD_DATA_PIN) << i);
        rt_pin_write(LCD_READ_PIN, 1);
    }
    return byte;
}

void lcd_ram_read(uint8_t addr, uint8_t *data, uint8_t n)
{
    rt_pin_mode(LCD_DATA_PIN, PIN_MODE_INPUT_PULLUP);
    lcd_ram_open(LCD_READ_RAM, addr);
    for (uint8_t i = 0; i < n; i++)
        data[i] = lcd_byte_read();
    rt_pin_write(LCD_CS_PIN, 1);
    rt_pin_mode(LCD_DATA_PIN, PIN_MODE_OUTPUT);
}

void lcd_init(void)
{
    lcd_pins_init();
    rt_thread_mdelay(LCD_START_MS);
    lcd_command(0x40);
    lcd_command(0x30);
    lcd_command(0x00);
    lcd_command(0x0a);
    lcd_command(0x02);
    lcd_command(0x06);
    if (!lcd_probe())
        g_init_flags.lcd = 1;
    rt_thread_mdelay(LCD_START_MS);
    output_b0_set(1);
    lcd_numbers_reset();
}

int lcd_start(void)
{
    lcd_init();
    return 0;
}

/* The board test of the display's pins turns them all over once a second. */
static void lcd_pins_set(uint8_t level)
{
    rt_pin_write(LCD_BACKLIGHT_PIN, level);
    rt_pin_write(LCD_CS_PIN, level);
    rt_pin_write(LCD_READ_PIN, level);
    rt_pin_write(LCD_WRITE_PIN, level);
    rt_pin_write(LCD_DATA_PIN, level);
}

void lcd_thread(void *parameter)
{
    float temp = 0.0f, hum = 0.0f;
    uint8_t level = 1;

    (void)parameter;
    for (;;) {
        rt_thread_mdelay(LCD_ROUND_MS);
        if (g_box.testing) {
            if (g_box.test_mode == MODE_MOTHER_BOARD) {
                lcd_pins_set(level);
                level = level != 1;
            }
            continue;
        }
        if (!g_init_flags.aht10) {
            aht10_read(&temp, &hum);
            g_box.temperature = (int8_t)(int)temp;
            g_box.humidity = (uint8_t)(uint32_t)hum;
            lcd_right_number_show(g_box.temperature);
            lcd_left_number_show(g_box.humidity);
        }
        lcd_slot_show(*g_lcd_addr);
    }
}

#define USAGE_TEMP "lcd temp    <temp>\t\t\t\t\t\t\t\t\t-lcd set temp, such as 'lcd temp 27'\n"
#define USAGE_HUM "lcd hum     <hum>  \t\t\t\t\t\t\t\t\t-lcd set hum, such as 'lcd hum 31'\n"
#define USAGE_LIGHT "lcd light   <0/1>  \t\t\t\t\t\t\t\t\t-lcd set light open/off\n"

/* Stock leaves the line on hum out when lcd stands alone. */
static void lcd_usage(int with_hum)
{
    rt_kprintf("Usage: \n");
    rt_kprintf("lcd init                   \t\t\t\t\t-lcd init to 0\n");
    rt_kprintf(USAGE_TEMP);
    if (with_hum)
        rt_kprintf(USAGE_HUM);
    rt_kprintf("lcd SlaveNumber <SlaveNum>          -lcd set slave number, such as lcd SlaveNum 1\n");
    rt_kprintf(USAGE_LIGHT);
}

void lcd_shell(int argc, char **argv)
{
    if (argc <= 1) {
        lcd_usage(0);
    } else if (strcmp(argv[1], "init") == 0) {
        lcd_init();
    } else if (strcmp(argv[1], "temp") == 0) {
        if (argc == 3)
            lcd_right_number_show((int8_t)atoi(argv[2]));
        else
            rt_kprintf(USAGE_TEMP);
    } else if (strcmp(argv[1], "hum") == 0) {
        if (argc == 3)
            lcd_left_number_show((uint8_t)atoi(argv[2]));
        else
            rt_kprintf(USAGE_HUM);
    } else if (strcmp(argv[1], "slave_num") == 0) {
        if (argc == 3)
            lcd_slot_show((uint8_t)atoi(argv[2]));
        else
            rt_kprintf("lcd slave_num <slave_num>          -lcd set slave number\n");
    } else if (strcmp(argv[1], "light") == 0) {
        if (argc == 3)
            output_b0_set((uint8_t)atoi(argv[2]));
        else
            rt_kprintf(USAGE_LIGHT);
    } else {
        lcd_usage(1);
    }
}
