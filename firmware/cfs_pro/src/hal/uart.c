/* CFS Pro main board: the serial port to the printer's bus, 0x08014774-0x08014a83 of cfs6_236. GPLv3. */
#include "bus.h"
#include "gd32f30x.h"
#include <rthw.h>

#define PORTS 3

static void (*uart_callbacks[PORTS])(uint8_t byte, uint8_t event);
uint8_t uart_rx_pool[128];
static struct ring uart_bytes;
int8_t uart_irq[PORTS] = {USART0_IRQn, USART1_IRQn, USART2_IRQn};
uint32_t uart_periph[PORTS] = {USART0, USART1, USART2};

static void uart0_init(uint32_t baudrate)
{
    LOG_D("UART", "%s, baudrate=%d", __func__, baudrate);
    rcu_periph_clock_enable(RCU_GPIOA);
    rcu_periph_clock_enable(RCU_USART0);
    gpio_init(GPIOA, GPIO_MODE_AF_PP, GPIO_OSPEED_10MHZ, GPIO_PIN_9);
    gpio_init(GPIOA, GPIO_MODE_IN_FLOATING, GPIO_OSPEED_10MHZ, GPIO_PIN_10);
    usart_deinit(USART0);
    usart_baudrate_set(USART0, baudrate);
    usart_transmit_config(USART0, USART_TRANSMIT_ENABLE);
    usart_receive_config(USART0, USART_RECEIVE_ENABLE);
    usart_enable(USART0);
}

void uart_console_rx(uint8_t byte, uint8_t event)
{
    if (event == UART_BYTE)
        ring_write(&uart_bytes, &byte, 1);
}

void uart_send_byte(uint8_t port, uint8_t byte)
{
    uint32_t periph = uart_periph[port];

    usart_data_transmit(periph, byte);
    for (int i = 0; i < 50000; i++) {
        if (usart_flag_get(periph, USART_FLAG_TBE))
            break;
    }
}

void uart_listen(uint8_t port, uint32_t timeout)
{
    uint32_t periph = uart_periph[port];
    int irq = uart_irq[port];

    usart_interrupt_enable(periph, USART_INT_RBNE);
    if (timeout == 0) {
        usart_interrupt_enable(periph, USART_INT_IDLE);
    } else {
        usart_receiver_timeout_threshold_config(periph, timeout);
        usart_receiver_timeout_enable(periph);
        usart_interrupt_enable(periph, USART_INT_RT);
    }
    nvic_irq_enable(irq, 1, 0);
}

static int uart(int argc, char **argv)
{
    if (argc > 1) {
        if (strcmp(argv[1], "init") == 0) {
            uint32_t timeout = atoi(argv[2]);

            uart0_init(230400);
            uart_callbacks[0] = uart_console_rx;
            uart_listen(0, timeout);
            ring_init(&uart_bytes, uart_rx_pool, sizeof(uart_rx_pool));
        } else if (strcmp(argv[1], "put") == 0) {
            const char *text = argv[2];
            uint8_t length = strlen(text);

            for (uint8_t i = 0; i < length; i++)
                uart_send_byte(0, text[i]);
        } else if (strcmp(argv[1], "get") == 0) {
            uint8_t byte[16];

            log_printf(0, "getc:");
            while (ring_read(&uart_bytes, byte, 1))
                log_printf(0, "0x%x ", byte[0]);
        } else if (strcmp(argv[1], "send") == 0) {
            uint8_t text[] = "U12345\r\n";

            for (uint8_t i = 0; i < 8; i++)
                uart_send_byte(0, text[i]);
        }
    } else {
        log_printf(0, "Usage: \n");
        log_printf(0, "uart <init> <timeout>--init\n");
        log_printf(0, "uart <put> <string> --put\n");
        log_printf(0, "uart <get> <char> --put\n");
    }
    return 0;
}
CONSOLE_COMMAND(uart, "uart [init/put/get] [timeout]");

void uart_init(uint8_t port, uint32_t baudrate)
{
    if (port == 0)
        uart0_init(baudrate);
}

void uart_put(uint8_t port, uint8_t byte)
{
    if (port < PORTS)
        uart_send_byte(port, byte);
}

void USART0_IRQHandler(void)
{
    uint32_t periph;

    rt_interrupt_enter();
    periph = uart_periph[0];
    if (usart_interrupt_flag_get(periph, USART_INT_FLAG_RBNE) && usart_flag_get(periph, USART_FLAG_RBNE)) {
        uint8_t byte = usart_data_receive(periph);

        if (uart_callbacks[0])
            uart_callbacks[0](byte, UART_BYTE);
        usart_interrupt_flag_clear(periph, USART_INT_FLAG_RBNE);
    } else if (usart_flag_get(periph, USART_FLAG_RT)) {
        usart_flag_clear(periph, USART_FLAG_RT);
        if (uart_callbacks[0])
            uart_callbacks[0](0, UART_TIMEOUT);
    } else if (usart_flag_get(periph, USART_FLAG_ORERR)) {
        if (uart_callbacks[0])
            uart_callbacks[0](0, UART_OVERRUN);
        usart_flag_clear(periph, USART_FLAG_ORERR);
    }
    rt_interrupt_leave();
}

void uart_start(uint8_t port, uint32_t timeout)
{
    if (port < PORTS)
        uart_listen(port, timeout);
}

void uart_callback(uint8_t port, void (*callback)(uint8_t byte, uint8_t event))
{
    if (port < PORTS)
        uart_callbacks[port] = callback;
}
