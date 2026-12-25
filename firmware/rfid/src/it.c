/* RFID board reference: the app's interrupt handlers (vector table entries into the app's code). GPLv3. */
#include "app.h"
#include "rfd0.h"

void HardFault_Handler(void)
{
    while (1) {
    }
}

void NMI_Handler(void)
{
    while (1) {
    }
}

void PendSV_Handler(void)
{
    while (1) {
    }
}

void SVC_Handler(void)
{
    while (1) {
    }
}

void USART0_IRQHandler(void)
{
    uint8_t ch = 0xFF;

    if (usart_interrupt_flag_get(USART0, USART_INT_FLAG_RBNE) && usart_flag_get(USART0, USART_FLAG_RBNE)) {
        ch = usart_data_receive(USART0);
        rx_head_filter(ch);
        usart_interrupt_flag_clear(USART0, USART_INT_FLAG_RBNE);
    } else if (usart_interrupt_flag_get(USART0, USART_INT_FLAG_IDLE)) {
        usart_interrupt_flag_clear(USART0, USART_INT_FLAG_IDLE);
        usart_data_receive(USART0);
    } else if (usart_flag_get(USART0, USART_FLAG_RT)) {
        usart_flag_clear(USART0, USART_FLAG_RT);
        usart_data_receive(USART0);
        rx_head_reset();
    } else if (usart_flag_get(USART0, USART_FLAG_ORERR)) {
        usart_flag_clear(USART0, USART_FLAG_ORERR);
        delay_ms(10);
    }
}

void SysTick_Handler(void)
{
    delay_tick();
}

void TIMER5_IRQHandler(void)
{
    uint32_t count;
    uint8_t ch;
    uint8_t step __attribute__((unused)); /* stock reads the step here and never uses it */

    if (timer_interrupt_flag_get(TIMER5, TIMER_INT_FLAG_UP)) {
        timer_interrupt_flag_clear(TIMER5, TIMER_INT_FLAG_UP);
        count = 0;
        while (1) {
            step = rx_frame.step;
            count = rx_ring_pop(&ch, 1);
            if (count) {
                rx_idle_ticks = 0;
            } else {
                if (rx_frame.step) {
                    rx_idle_ticks++;
                    if (rx_idle_ticks >= 100) {
                        rx_idle_ticks = 0;
                        rx_frame.step = 0;
                    }
                }
                return;
            }
            switch (rx_frame.step) {
            case 0:
                if (ch == 0xF7) {
                    rx_frame.left = 0;
                    rx_frame.step = 1;
                }
                break;
            case 1:
                if (ch == 0x11 || ch == 0xFF) {
                    rx_frame.frame.addr = ch;
                    rx_frame.step = 2;
                } else {
                    rx_frame.step = 0;
                }
                break;
            case 2:
                if (ch >= 3) {
                    rx_frame.frame.len = ch;
                    rx_frame.left = ch - 3;
                    rx_frame.step = 3;
                } else {
                    rx_frame.step = 0;
                }
                break;
            case 3:
                rx_frame.frame.state = ch;
                rx_frame.step = 4;
                break;
            case 4:
                rx_frame.frame.cmd = ch;
                if (rx_frame.left == 0) {
                    rx_frame.step = 6;
                } else {
                    rx_frame.step = 5;
                }
                break;
            case 5:
                rx_frame.frame.data[rx_frame.frame.len - rx_frame.left - 3] = ch;
                rx_frame.left--;
                if (rx_frame.left == 0) {
                    rx_frame.step = 6;
                }
                break;
            case 6:
                rx_frame.frame.crc = ch;
                if (frame_check(rx_frame.frame)) {
                    cmd_dispatch(rx_frame.frame);
                } else {
                    if (rx_frame.frame.addr == 0x11) {
                        reply_send(rx_frame.frame.cmd, 2, 0, 0);
                    }
                }
                rx_frame.step = 0;
                break;
            default:
                rx_frame.step = 0;
                break;
            }
        }
    }
}
