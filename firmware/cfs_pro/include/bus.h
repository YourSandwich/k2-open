/* CFS Pro main board: serial port, flash, CAN and lights (src/hal/, src/bus/). Names are ours where the image has
 * none. GPLv3. */
#ifndef CFS_PRO_BUS_H
#define CFS_PRO_BUS_H

#include "hal.h"

/* ring.c: RT-Thread's ring buffer; the index's lowest bit turns when it passes the end */
struct ring {
    uint8_t *pool;
    uint32_t read_mirror : 1;
    uint32_t read_index : 31;
    uint32_t write_mirror : 1;
    uint32_t write_index : 31;
    int32_t size;
};
void ring_init(struct ring *ring, uint8_t *pool, uint32_t size);
uint32_t ring_used(struct ring *ring);
uint32_t ring_write(struct ring *ring, const uint8_t *data, uint32_t length);
uint32_t ring_read(struct ring *ring, uint8_t *data, uint32_t length);

/* uart.c: only port 0 has pins; the callback gets a byte or what went wrong */
enum { UART_BYTE, UART_TIMEOUT = 2, UART_OVERRUN };
void uart_init(uint8_t port, uint32_t baudrate);
void uart_put(uint8_t port, uint8_t byte);
void uart_start(uint8_t port, uint32_t timeout);
void uart_callback(uint8_t port, void (*callback)(uint8_t byte, uint8_t event));

/* flash.c */
void flash_erase(uint32_t address, uint16_t pages);
void flash_write(uint32_t address, const uint32_t *words, uint32_t count);
uint32_t flash_read(uint32_t address);

/* can.c */
struct can_message {
    uint32_t id;
    uint32_t length;
    uint8_t data[8];
};
void can_setup(void);
int can_mailbox_free(void);
uint8_t can_send(const struct can_message *message);
void can_callback_set(void (*callback)(const struct can_message *message));

/* rs485.c, canbus.c: the same frames over both; 0xFE and 0xFF are for everybody */
#define BUS_HEAD 0xF7
#define BUS_ALL_BOXES 0xEB
#define BUS_ALL 0xFE
enum { BUS_RS485, BUS_CAN };
uint8_t bus_address(void);
uint8_t bus_address_set(uint8_t address);
void rs485_send(uint8_t address, uint8_t command, uint8_t status, const uint8_t *data, uint8_t length);
void rs485_reply(uint8_t command, uint8_t status, const uint8_t *data, uint8_t length);
void rs485_init(void);
void rs485_poll(void);
void canbus_send(uint8_t address, uint8_t command, uint8_t status, const uint8_t *data, uint8_t length);
void canbus_init(void);
void canbus_poll(void);
uint8_t crc8(const uint8_t *data, uint32_t length);

/* commands.c */
void box_command(uint8_t bus, uint8_t address, uint8_t command, const uint8_t *data, uint8_t length);

/* odom.c */
struct odom {
    int32_t steps;
    uint8_t pin;
    uint8_t forward;
    uint8_t level;
};
void odom_init(struct odom *odom);
void odom_reset(struct odom *odom);
float odom_get(struct odom *odom);
void odom_direction(struct odom *odom, uint8_t forward);

#endif
