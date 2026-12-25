/* CFS Pro main board: the frames of the printer's RS485 bus, 0x0800de24-0x0800e157 of cfs6_236. A frame is 0xF7,
 * address, length, status, command, data, checksum; the length counts from the status to the checksum. GPLv3. */
#include "bus.h"
#include <rthw.h>

enum { RX_WAIT, RX_HEAD, RX_OPEN };
enum { FRAME_WAIT, FRAME_ADDRESS, FRAME_LENGTH, FRAME_STATUS, FRAME_COMMAND, FRAME_DATA, FRAME_CHECKSUM };

struct rs485_frame {
    uint8_t address;
    uint8_t length;
    uint8_t status;
    uint8_t command;
    uint8_t data[200];
    uint8_t checksum;
};

struct rs485_parser {
    uint8_t state;
    uint8_t left;
    struct rs485_frame frame;
    uint32_t unused;
};

struct rs485_parser rs485_parser;
static uint8_t rs485_address = 0xFE;
static uint8_t rs485_head[2];
static uint32_t rs485_idle;
static uint8_t rs485_pool[256];
static struct ring rs485_ring;
static uint8_t rs485_state;

static void rs485_rx(uint8_t byte, uint8_t event)
{
    if (event == UART_BYTE) {
        uint8_t data = byte;

        switch (rs485_state) {
        case RX_WAIT:
            if (byte == BUS_HEAD) {
                rs485_head[0] = byte;
                rs485_state = RX_HEAD;
            }
            break;
        case RX_HEAD:
            rs485_head[1] = byte;
            if (rs485_head[0] == BUS_HEAD && (byte == rs485_address || byte == BUS_ALL_BOXES || byte >= BUS_ALL)) {
                ring_write(&rs485_ring, rs485_head, 2);
                rs485_state = RX_OPEN;
            } else {
                rs485_state = RX_WAIT;
            }
            break;
        case RX_OPEN:
            ring_write(&rs485_ring, &data, 1);
            break;
        }
    } else if (event == UART_TIMEOUT) {
        rs485_state = RX_WAIT;
    }
}

uint8_t bus_address(void)
{
    return rs485_address;
}

uint8_t bus_address_set(uint8_t address)
{
    if (address >= 1 && address <= 4)
        rs485_address = address;
    return rs485_address;
}

void rs485_send(uint8_t address, uint8_t command, uint8_t status, const uint8_t *data, uint8_t length)
{
    uint8_t frame[length + 6];

    frame[0] = BUS_HEAD;
    frame[1] = address;
    frame[2] = length + 3;
    frame[3] = status;
    frame[4] = command;
    for (int i = 0; i < length; i++)
        frame[5 + i] = data[i];
    frame[length + 5] = crc8(&frame[2], length + 3);
    for (uint8_t i = 0; i < length + 6; i++)
        uart_put(0, frame[i]);
}

void rs485_reply(uint8_t command, uint8_t status, const uint8_t *data, uint8_t length)
{
    rs485_send(rs485_address, command, status, data, length);
}

void rs485_init(void)
{
    uart_init(0, 230400);
    uart_callback(0, rs485_rx);
    uart_start(0, 230);
    rs485_parser.state = FRAME_WAIT;
    ring_init(&rs485_ring, rs485_pool, sizeof(rs485_pool));
}

int rs485_frame_good(struct rs485_frame frame)
{
    uint8_t counted[frame.length];

    counted[0] = frame.length;
    counted[1] = frame.status;
    counted[2] = frame.command;
    for (int i = 0; i < frame.length - 3; i++)
        counted[3 + i] = frame.data[i];
    return frame.checksum == crc8(counted, frame.length);
}

void rs485_poll(void)
{
    uint8_t byte;

    while (rs485_state == RX_WAIT) {
        rt_base_t level = rt_hw_interrupt_disable();
        int16_t got = ring_read(&rs485_ring, &byte, 1);

        rt_hw_interrupt_enable(level);
        if (got > 0) {
            rs485_idle = 0;
        } else {
            if (rs485_parser.state != FRAME_WAIT) {
                rs485_idle++;
                if (rs485_idle >= 100) {
                    rs485_idle = 0;
                    rs485_parser.state = FRAME_WAIT;
                }
            }
            return;
        }
        switch (rs485_parser.state) {
        case FRAME_WAIT:
            if (byte == BUS_HEAD) {
                rs485_parser.left = 0;
                rs485_parser.state = FRAME_ADDRESS;
            }
            break;
        case FRAME_ADDRESS:
            if (byte == rs485_address || byte == BUS_ALL_BOXES || byte >= BUS_ALL) {
                rs485_parser.frame.address = byte;
                rs485_parser.state = FRAME_LENGTH;
            } else {
                rs485_parser.state = FRAME_WAIT;
            }
            break;
        case FRAME_LENGTH:
            if (byte >= 3 && byte - 3 <= 200) {
                rs485_parser.left = byte - 3;
                rs485_parser.frame.length = byte;
                rs485_parser.state = FRAME_STATUS;
            } else {
                rs485_parser.state = FRAME_WAIT;
            }
            break;
        case FRAME_STATUS:
            if (byte == 0 || byte == 0xFF) {
                rs485_parser.frame.status = byte;
                rs485_parser.state = FRAME_COMMAND;
            } else {
                rs485_parser.state = FRAME_WAIT;
            }
            break;
        case FRAME_COMMAND:
            rs485_parser.frame.command = byte;
            if (rs485_parser.left == 0)
                rs485_parser.state = FRAME_CHECKSUM;
            else
                rs485_parser.state = FRAME_DATA;
            break;
        case FRAME_DATA:
            rs485_parser.frame.data[rs485_parser.frame.length - 3 - rs485_parser.left] = byte;
            rs485_parser.left--;
            if (rs485_parser.left == 0)
                rs485_parser.state = FRAME_CHECKSUM;
            break;
        case FRAME_CHECKSUM:
            rs485_parser.frame.checksum = byte;
            if (rs485_frame_good(rs485_parser.frame)) {
                if (rs485_parser.frame.address != 0xFF || rs485_parser.frame.command == 0x0B)
                    box_command(BUS_RS485, rs485_parser.frame.address, rs485_parser.frame.command,
                                rs485_parser.frame.data, rs485_parser.frame.length);
            } else if (rs485_parser.frame.address == rs485_address) {
                rs485_reply(rs485_parser.frame.command, 2, NULL, 0);
            }
            rs485_parser.state = FRAME_WAIT;
            break;
        default:
            rs485_parser.state = FRAME_WAIT;
            break;
        }
    }
}
