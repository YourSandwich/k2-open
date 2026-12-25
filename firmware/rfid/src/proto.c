/* RFID board reference: the host protocol on USART0, its receive pre-filter, the TIMER5 tick and GET_RFID
 * (notes/boards/rfd0_010.md, host protocol). GPLv3. */
#include "app.h"
#include "rfd0.h"

uint8_t rx_head[2];
uint8_t rx_head_state;
rx_frame_t rx_frame;
uint32_t rx_idle_ticks;

void cmd_get_rfid(void)
{
    uint8_t len;
    union {
        rfid_info_t info;
        uint8_t raw[sizeof(rfid_info_t)];
    } reply;

    gpio_bit_reset(GPIOA, GPIO_PIN_6);
    len = 0;
    if (rfid_info_valid) {
        /* Stock moves each byte on its own: memcpy here, and byte stores below, compile to that; an assignment or a
         * string memcpy loads whole fields first. */
        reply.info.month = rfid_store.info.month;
        memcpy(&reply.info.day, &rfid_store.info.day, sizeof(rfid_store.info.day));
        memcpy(&reply.info.year, &rfid_store.info.year, sizeof(rfid_store.info.year));
        memcpy(&reply.info.supplier, &rfid_store.info.supplier, sizeof(rfid_store.info.supplier));
        memcpy(&reply.info.batch, &rfid_store.info.batch, sizeof(rfid_store.info.batch));
        memcpy(reply.info.mat_id, rfid_store.info.mat_id, sizeof(rfid_store.info.mat_id));
        memcpy(reply.info.color, rfid_store.info.color, sizeof(rfid_store.info.color));
        memcpy(&reply.info.len, &rfid_store.info.len, sizeof(rfid_store.info.len));
        memcpy(reply.info.number, rfid_store.info.number, sizeof(rfid_store.info.number));
        memcpy(reply.info.reserve, rfid_store.info.reserve, sizeof(rfid_store.info.reserve));
        len = 40;
    } else {
        reply.raw[0] = 'u';
        reply.raw[1] = 'n';
        reply.raw[2] = 'k';
        reply.raw[3] = 'n';
        reply.raw[4] = 'o';
        reply.raw[5] = 'w';
        reply.raw[6] = 'n';
        len = 7;
    }
    reply_send(2, 0, reply.raw, len);
}

void rx_head_filter(uint8_t ch)
{
    switch (rx_head_state) {
    case 0:
        rx_head[0] = ch;
        rx_head_state = 1;
        break;
    case 1:
        rx_head[1] = ch;
        if (rx_head_check(rx_head)) {
            rx_ring_push(rx_head[0]);
            rx_ring_push(rx_head[1]);
            rx_head_state = 2;
        } else {
            rx_head_state = 3;
        }
        break;
    case 2:
        rx_ring_push(ch);
        break;
    default:
        break;
    }
}

void rx_head_reset(void)
{
    rx_head_state = 0;
}

void timer5_init(void)
{
    timer_parameter_struct timer_initpara;

    rcu_periph_clock_enable(RCU_TIMER5);
    timer_deinit(TIMER5);
    timer_struct_para_init(&timer_initpara);
    timer_initpara.prescaler = 71;
    timer_initpara.alignedmode = 0;
    timer_initpara.counterdirection = 0;
    timer_initpara.period = 1000;
    timer_initpara.clockdivision = 0;
    timer_initpara.repetitioncounter = 0;
    timer_init(TIMER5, &timer_initpara);
    timer_enable(TIMER5);
    nvic_irq_enable(TIMER5_IRQn, 0);
    timer_interrupt_enable(TIMER5, 1);
    rx_frame.step = 0;
}

#define RX_RING_SIZE 1024

uint8_t rx_ring[RX_RING_SIZE];
uint16_t rx_ring_head;
uint16_t rx_ring_tail;
uint8_t rx_ring_full;

void rx_ring_push(uint8_t ch)
{
    if (rx_ring_full) {
        return;
    }
    rx_ring[rx_ring_head] = ch;
    rx_ring_head++;
    if (rx_ring_head >= RX_RING_SIZE) {
        rx_ring_head = 0;
    }
    if (rx_ring_head == rx_ring_tail) {
        rx_ring_full = 1;
    }
}

uint8_t rx_head_check(uint8_t *head)
{
    if (head[0] == 0xF7 && (head[1] == 0x11 || head[1] == 0xFF)) {
        return 1;
    }
    return 0;
}

uint8_t crc8(uint8_t *data, uint32_t len)
{
    uint8_t crc = 0;
    uint32_t i;
    uint32_t j;

    for (i = 0; i < len; i++) {
        crc ^= data[i];
        for (j = 0; j < 8; j++) {
            if (crc & 0x80) {
                crc = (crc << 1) ^ 0x07;
            } else {
                crc <<= 1;
            }
        }
    }
    return crc;
}

/* The frame always carries 0x11, whatever addr says. */
void reply_frame(uint8_t addr, uint8_t cmd, uint8_t state, uint8_t *data, uint8_t len)
{
    uint8_t k;
    uint8_t frame[len + 6];
    int i;

    frame[0] = 0xF7;
    frame[1] = 0x11;
    frame[2] = len + 3;
    frame[3] = state;
    frame[4] = cmd;
    for (i = 0; i < len; i++) {
        frame[5 + i] = data[i];
    }
    frame[len + 5] = crc8(&frame[2], len + 3);
    for (k = 0; k < len + 6; k++) {
        usart_data_transmit(USART0, frame[k]);
        while (!usart_flag_get(USART0, USART_FLAG_TBE)) {
        }
    }
}

void reply_send(uint8_t cmd, uint8_t state, uint8_t *data, uint8_t len)
{
    reply_frame(0x11, cmd, state, data, len);
}

void cmd_dispatch(frame_t frame)
{
    switch (frame.cmd) {
    case 2:
        cmd_get_rfid();
        break;
    case 20: {
        uint8_t len = 27;
        uint8_t version[27];

        memset(version, 0, sizeof(version));
        version[0] = '0';
        version[1] = '1';
        version[2] = '0';
        reply_send(20, 0, version, len);
        break;
    }
    case 11:
        if (frame.data[0] == 0) {
            disable_irq();
            nvic_system_reset();
        }
        break;
    default:
        break;
    }
}

uint8_t frame_check(frame_t frame)
{
    uint8_t len = frame.len;
    uint8_t buf[len];
    int i;

    buf[0] = frame.len;
    buf[1] = frame.state;
    buf[2] = frame.cmd;
    for (i = 0; i < len - 3; i++) {
        buf[i + 3] = frame.data[i];
    }
    return frame.crc == crc8(buf, len);
}

uint32_t rx_ring_pop(uint8_t *buf, uint32_t max)
{
    uint32_t unused __attribute__((unused)) = 0; /* stock zeroes it and never reads it */
    uint8_t ch;
    uint32_t want = max;

    while (max) {
        if (rx_ring_tail == rx_ring_head && !rx_ring_full) {
            break;
        }
        ch = rx_ring[rx_ring_tail];
        rx_ring_tail++;
        if (rx_ring_tail >= RX_RING_SIZE) {
            rx_ring_tail = 0;
        }
        if (rx_ring_full == 1) {
            rx_ring_full = 0;
        }
        *buf = ch;
        buf++;
        max--;
    }
    return want - max;
}

void usart_init(void)
{
    rcu_periph_clock_enable(RCU_GPIOA);
    rcu_periph_clock_enable(RCU_USART0);
    gpio_af_set(GPIOA, GPIO_AF_1, GPIO_PIN_9);
    gpio_af_set(GPIOA, GPIO_AF_1, GPIO_PIN_10);
    gpio_mode_set(GPIOA, GPIO_MODE_AF, GPIO_PUPD_PULLUP, GPIO_PIN_9);
    gpio_output_options_set(GPIOA, GPIO_OTYPE_PP, GPIO_OSPEED_1, GPIO_PIN_9);
    gpio_mode_set(GPIOA, GPIO_MODE_AF, GPIO_PUPD_PULLUP, GPIO_PIN_10);
    gpio_output_options_set(GPIOA, GPIO_OTYPE_PP, GPIO_OSPEED_1, GPIO_PIN_10);
    usart_deinit(USART0);
    usart_word_length_set(USART0, 0);
    usart_stop_bit_set(USART0, 0);
    usart_parity_config(USART0, 0);
    usart_baudrate_set(USART0, 230400);
    usart_receive_config(USART0, USART_RECEIVE_ENABLE);
    usart_transmit_config(USART0, USART_TRANSMIT_ENABLE);
    usart_receiver_timeout_threshold_config(USART0, 230);
    usart_receiver_timeout_enable(USART0);
    usart_enable(USART0);
    nvic_irq_enable(USART0_IRQn, 0);
    usart_interrupt_enable(USART0, USART_INT_RBNE);
    usart_interrupt_enable(USART0, USART_INT_RT);
}
