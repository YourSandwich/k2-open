/* cfs0 app: what stock's image holds and nothing in it calls: helpers next to the functions they belong to, and the
 * outgoing half of the byte buffer. firmware/cfs/functions_unused.tsv has their addresses. */
#include "app_l3up.h"
#include "cfs0.h"

#define USART_TRANSMIT_EMPTY 7U
#define BOX_ID_PINS 2
#define PIN_INPUT 1
#define FRAME_HEAD 0xf7
#define ADDR_ALL_NEW 0xfe
#define ADDR_ALL 0xff
#define LCD_CS_PIN 33
#define LCD_WRITE_RAM 0xa0
#define BUF_WRITING 1U
#define BUF_READING 2U
#define BUF_MOVING 4U
#define PRETENSION_POLLS 605
#define CHIP_UID ((const volatile uint32_t *)0x1ffff7acU) /* not this chip's id, which lies at 0x1ffff7e8 */

/* A frame's bytes in the order they come, without the head; the crc behind room for the longest data. */
struct frame_parts {
    uint8_t addr;
    uint8_t length;
    uint8_t cmd;
    uint8_t sub;
    uint8_t data[100];
    uint8_t crc;
};

void __aeabi_memmove(void *dest, const void *src, size_t n);

int uart1_putc(int c)
{
    usart_data_transmit(USART1, (uint8_t)c);
    while (usart_flag_get(USART1, USART_TRANSMIT_EMPTY) == RESET) {
    }
    return c;
}

void box_id_pins_mode(void)
{
    for (uint32_t i = 0; i < BOX_ID_PINS; i++)
        rt_pin_mode((int32_t)g_words_2000001c[i], PIN_INPUT);
}

uint8_t box_id_read(void)
{
    uint8_t bits = 0;
    for (uint32_t i = 0; i < BOX_ID_PINS; i++)
        bits |= (uint8_t)(rt_pin_read((int32_t)g_words_2000001c[i]) << i);
    uint8_t id = (uint8_t)(bits + 1);
    rt_kprintf("485 uid = %d\n", id);
    return id;
}

/* mode 0 stops at the hub, 1 goes on to the buffer. */
int cmd_parse_out(uint8_t slot, int mode)
{
    rt_kprintf("cmd_parse_out %d!\n", slot);
    slot_output_set(slot, 0, g_feed_speeds->feeder_forward);
    int ret = hub_input_wait(slot, 1000, 0, 10);
    rt_kprintf("--------------------out ret = %d\n", ret);
    if (ret != 0) {
        hub_stop();
        feeders_stop();
        return 5;
    }
    if (mode == 0) {
        feeders_stop();
        return 0;
    }
    if (mode != 1)
        return ret;
    ret = feed_hub_outside(slot, 0);
    if (ret != 0)
        return ret;
    hub_forward(g_feed_speeds->hub_forward);
    ret = buffer_wait(1, 30000);
    hub_stop();
    if (ret != 0) {
        rt_kprintf("buffer_fill_timeout\n");
        return 6;
    }
    return 0;
}

/* The last test is never true: left has wrapped to 0xffff by then, so a wait that runs out says 0, too. */
int pretension_wait(void)
{
    uint16_t left = PRETENSION_POLLS;
    uint8_t state = g_box.state;
    if (state == BOX_PRELOAD)
        return 1;
    if (state != BOX_IDLE)
        return 2;
    while (g_engine.state == STATE_PRETENSION) {
        rt_thread_mdelay(100);
        if (left-- == 0)
            return left == 0;
    }
    return 0;
}

void lcd_ram_write_word(uint8_t addr, uint16_t bits)
{
    rt_pin_write(LCD_CS_PIN, 0);
    lcd_bits_msb(LCD_WRITE_RAM, 3);
    lcd_bits_msb((uint8_t)(addr << 2), 6);
    lcd_bits_lsb(bits, 16);
    rt_pin_write(LCD_CS_PIN, 1);
}

uint8_t crc8_of_5(const uint8_t *data)
{
    uint8_t copy[5];
    for (uint32_t i = 0; i < sizeof copy; i++)
        copy[i] = data[i];
    return crc8(copy, sizeof copy);
}

uint8_t frame_sub(const uint8_t *frame)
{
    return frame[4];
}

uint8_t frame_addr(const uint8_t *frame)
{
    return frame[1];
}

int frame_head_ok(const uint8_t *frame, uint32_t addr)
{
    if (frame[0] != FRAME_HEAD) {
        rt_kprintf("\033[0m[D/RS485_AUTO_ADDR] ");
        rt_kprintf("error package->head is %02X\n", frame[0]);
        rt_kprintf("\033[0m\n");
        return 0;
    }
    if (frame[1] != ADDR_ALL && frame[1] != ADDR_ALL_NEW && frame[1] != addr)
        return 0;
    return (uint32_t)(frame[2] - 3) < 98;
}

int frame_crc_print(const uint8_t *frame)
{
    uint8_t sent = frame[2 + frame[2]];
    uint8_t ours = frame_crc(frame);
    rt_kprintf("\033[0m[D/RS485_AUTO_ADDR] ");
    rt_kprintf("package_crc is %02X, cal_crc is %02X\n", sent, ours);
    rt_kprintf("\033[0m\n");
    return sent == ours;
}

void addr_frame_unpack(const uint8_t *frame, struct frame_parts *out)
{
    out->addr = frame[1];
    out->length = frame[2];
    out->cmd = frame[3];
    out->sub = frame[4];
    __aeabi_memcpy(out->data, frame + 5, frame[2]);
    out->crc = frame[2 + frame[2]];
}

int rfid_ext_reg_bits(uint8_t reader, uint8_t addr, uint8_t mask, int set)
{
    uint8_t v;
    rfid_ext_reg_get(reader, addr, &v);
    v = set ? (uint8_t)(v | mask) : (uint8_t)(v & ~mask);
    return rfid_ext_reg_set(reader, addr, v);
}

uint8_t buf_flags(const struct buf *b)
{
    return b->flags;
}

int buf_write(struct buf *b, const uint8_t *src, uint32_t len)
{
    if (b->flags & (BUF_MOVING | BUF_WRITING))
        return -1;
    uint32_t n = (uint16_t)(b->size - b->wr);
    int16_t count = (int16_t)(n > len ? len : n);
    b->flags |= BUF_WRITING;
    __aeabi_memcpy(b->base + b->wr, src, (uint32_t)count);
    b->wr = (uint16_t)(b->wr + count);
    b->flags &= (uint8_t)~BUF_WRITING;
    return count;
}

int buf_read(struct buf *b, uint8_t *dst, uint32_t len)
{
    if (b->flags & (BUF_MOVING | BUF_READING))
        return -1;
    uint32_t n = (uint16_t)(b->wr - b->rd);
    int16_t count = (int16_t)(n > len ? len : n);
    b->flags |= BUF_READING;
    __aeabi_memcpy(dst, b->base + b->rd, (uint32_t)count);
    b->rd = (uint16_t)(b->rd + count);
    b->flags &= (uint8_t)~BUF_READING;
    return count;
}

/* Takes the first n bytes out and moves what follows down. */
int buf_drop(struct buf *b, uint32_t n)
{
    if (b->flags & (BUF_READING | BUF_WRITING | BUF_MOVING))
        return -1;
    b->flags |= BUF_MOVING;
    if (b->rd > n) {
        __aeabi_memmove(b->base + (b->rd - n), b->base + b->rd, (uint16_t)(b->wr - b->rd));
        b->rd = (uint16_t)(b->rd - n);
        b->wr = (uint16_t)(b->wr - n);
    } else if (b->wr < n) {
        b->rd = 0;
        b->wr = 0;
    } else {
        __aeabi_memmove(b->base, b->base + n, (uint16_t)(b->wr - n));
        b->rd = 0;
        b->wr = (uint16_t)(b->wr - n);
    }
    b->flags &= (uint8_t)~BUF_MOVING;
    return 0;
}

int feeder_forward(uint8_t slot)
{
    return feeder_dir((int8_t)slot) == 1;
}

void float_to_bytes(uint8_t *dst, float value)
{
    g_conv32.f = value;
    for (int i = 0; i < 4; i++)
        dst[i] = g_conv32.b[i];
}

int rfid_tag_read_once(uint8_t reader, uint8_t antenna)
{
    return fm15_tag_read(&g_rfid_readers[(uint8_t)(antenna + reader * 2)]);
}

int rfid_slot_tag_read(uint32_t slot, uint8_t tries)
{
    if (slot >= 4)
        return 5;
    do {
        int ret = fm15_tag_read(&g_rfid_readers[slot]);
        if (ret == 0)
            return ret;
    } while (tries != 0 && --tries != 0);
    return 3;
}

struct tag_field {
    const char *name;
    uint8_t at;
    uint8_t length;
};

/* tag_text_print, but always to both consoles. */
void tag_text_print_both(uint8_t reader, uint8_t antenna)
{
    static const struct tag_field fields[] = {{"year", 3, 2},   {"month", 0, 1}, {"day", 1, 2},     {"supplier", 5, 4},
                                              {"batch", 9, 2},  {"mat id", 11, 6}, {"color", 17, 7}, {"len", 24, 4},
                                              {"number", 28, 6}, {"reserve", 34, 6}};
    const char *text = (const char *)&g_tag_text[reader][antenna];
    rt_kprintf("------------base %d info-------------\n", reader);
    printf("------------base %d info-------------\n", reader);
    for (const struct tag_field *f = fields; f < fields + sizeof fields / sizeof *fields; f++) {
        rt_kprintf("%s is ", f->name);
        printf("%s is ", f->name);
        for (uint8_t i = 0; i < f->length; i++) {
            rt_kprintf("%c", text[f->at + i]);
            printf("%c", text[f->at + i]);
        }
        rt_kprintf("\n");
        printf("\n");
    }
}

int tag_length_get(uint8_t *out, uint8_t slot)
{
    const struct tag_high *high = &g_tag_high[slot >> 1][slot & 1];
    if (high->valid) {
        __aeabi_memcpy(out, &high->length, sizeof high->length);
        return sizeof high->length;
    }
    __aeabi_memcpy(out, "unknown", 7);
    return 7;
}

void input_pins_write(uint8_t level)
{
    for (uint8_t i = 0; i < INPUT_PINS; i++)
        rt_pin_write(g_input_pins[i], level);
}

/* A slot of its own is only checked, any other number looks for the one slot whose hub input is low. */
int hub_slot_find(uint32_t slot, uint8_t *found)
{
    if (slot < 4) {
        *found = (uint8_t)slot;
        return hub_input_read((uint8_t)slot) == 0 ? 0 : 22;
    }
    uint8_t low = 0;
    for (int i = 0; i < 4; i++) {
        if (hub_input_read((uint8_t)i) == 0) {
            low++;
            *found = (uint8_t)i;
        }
    }
    if (low == 0)
        return 22;
    return low == 1 ? 0 : 21;
}

uint8_t hub_inputs_but(uint32_t skip)
{
    uint8_t mask = 0;
    for (uint8_t i = 0; i < 4; i++) {
        if (i != skip && hub_input_read(i) == 0)
            mask |= (uint8_t)(1U << i);
    }
    return mask;
}

/* Copies the whole struct, with whatever stands behind the data on the stack. */
void frame_unpack(struct frame_parts *to, const uint8_t *frame)
{
    struct frame_parts out;
    out.addr = frame[1];
    out.length = frame[2];
    out.cmd = frame[3];
    out.sub = frame[4];
    __aeabi_memcpy(out.data, frame + 5, (uint32_t)(frame[2] - 3));
    out.crc = frame[2 + out.length];
    __aeabi_memcpy(to, &out, sizeof out);
}

int feed_all_test(void)
{
    uint8_t mask;
    engine_halt();
    for (uint8_t slot = 0; slot < 4; slot++) {
        feed_top_to_hub(slot);
        hub_forward(150);
        rt_thread_mdelay(1000);
        hub_stop();
        slots_pull_back(slot, 1, &mask);
    }
    return 0;
}

void led_restore(void)
{
    if (g_led.at_01 == 0) {
        g_led.at_01 = 1;
        led_idle_show();
        return;
    }
    g_led.mode = g_box.led_mode;
    g_led.showing = 0;
}

void pins_56_57_input(void)
{
    rt_pin_mode(57, PIN_INPUT);
    rt_pin_mode(56, PIN_INPUT);
}

void chip_uid_read(void)
{
    g_chip_uid[0] = CHIP_UID[0];
    g_chip_uid[1] = CHIP_UID[1];
    g_chip_uid[2] = CHIP_UID[2];
}

void chip_uid_print(void)
{
    rt_kprintf("sys_uid[0] = 0x%x\n", g_chip_uid[0]);
    rt_kprintf("sys_uid[1] = 0x%x\n", g_chip_uid[1]);
    rt_kprintf("sys_uid[2] = 0x%x\n", g_chip_uid[2]);
}
