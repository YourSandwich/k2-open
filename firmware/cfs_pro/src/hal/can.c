/* CFS Pro main board: the CAN controller, 500 kbit/s on pins A11 and A12, 0x08015170-0x0801529b of cfs6_236. GPLv3. */
#include "bus.h"
#include "gd32f30x.h"

void (*can_callback)(const struct can_message *message);

void can_setup(void)
{
    can_parameter_struct can;
    can_filter_parameter_struct filter;

    rcu_periph_clock_enable(RCU_CAN0);
    rcu_periph_clock_enable(RCU_GPIOA);
    gpio_init(GPIOA, GPIO_MODE_AF_PP, GPIO_OSPEED_10MHZ, GPIO_PIN_12);
    gpio_init(GPIOA, GPIO_MODE_IPU, GPIO_OSPEED_10MHZ, GPIO_PIN_11);
    rt_pin_mode(15, PIN_OUTPUT);
    rt_pin_write(15, 0);
    nvic_irq_enable(USBD_LP_CAN0_RX0_IRQn, 1, 1);
    can_struct_para_init(CAN_INIT_STRUCT, &can);
    can_struct_para_init(CAN_FILTER_STRUCT, &filter);
    can_deinit(CAN0);
    can.working_mode = CAN_NORMAL_MODE;
    can.resync_jump_width = CAN_BT_SJW_1TQ;
    can.time_segment_1 = CAN_BT_BS1_7TQ;
    can.time_segment_2 = CAN_BT_BS2_2TQ;
    can.time_triggered = DISABLE;
    can.auto_bus_off_recovery = ENABLE;
    can.auto_wake_up = DISABLE;
    can.auto_retrans = DISABLE;
    can.rec_fifo_overwrite = DISABLE;
    can.trans_fifo_order = ENABLE;
    can.prescaler = rcu_clock_freq_get(CK_APB1) / 5000000;
    can_init(CAN0, &can);
    filter.filter_number = 0;
    filter.filter_mode = CAN_FILTERMODE_MASK;
    filter.filter_bits = CAN_FILTERBITS_32BIT;
    filter.filter_list_high = 0;
    filter.filter_list_low = 0;
    filter.filter_mask_high = 0;
    filter.filter_mask_low = 0;
    filter.filter_fifo_number = CAN_FIFO0;
    filter.filter_enable = ENABLE;
    can_filter_init(&filter);
    can_interrupt_enable(CAN0, CAN_INT_RFNE0);
}

int can_mailbox_free(void)
{
    return (CAN_TSTAT(CAN0) & CAN_TSTAT_TME0) || (CAN_TSTAT(CAN0) & CAN_TSTAT_TME1) ||
           (CAN_TSTAT(CAN0) & CAN_TSTAT_TME2);
}

/* The number of bytes sent, 0xFF when no mailbox is free. */
uint8_t can_send(const struct can_message *message)
{
    can_trasnmit_message_struct frame;

    frame.tx_sfid = message->id;
    frame.tx_efid = 0;
    frame.tx_ft = CAN_FT_DATA;
    frame.tx_ff = CAN_FF_STANDARD;
    frame.tx_dlen = message->length > 8 ? 8 : message->length;
    memcpy(frame.tx_data, message->data, 8);
    if (can_message_transmit(CAN0, &frame) == CAN_NOMAILBOX)
        return 0xFF;
    return frame.tx_dlen;
}

void can_callback_set(void (*callback)(const struct can_message *message))
{
    can_callback = callback;
}
