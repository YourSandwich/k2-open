/* CFS main board reference: SEGGER RTT's RAM in cfs0_153's order, .data (0x20000ba4-0x20000baf) then .bss
 * (0x20005f24-0x200063eb). A differential run leaves this file out: its rows pin these names to stock. Follows
 * SEGGER's RTT, Copyright (c) SEGGER Microcontroller GmbH (BSD, firmware/LICENSE.segger). GPLv3. */
#include "cfs0.h"
#include "segger_rtt.h"

unsigned char rtt_active_terminal CFS0_RW(rtt_active_terminal) = 0;
unsigned rtt_wait_credit = 8;
unsigned rtt_wait_reload = 0x80000;
rtt_control_block _SEGGER_RTT;
char rtt_up_buffer[1024];
char rtt_down_buffer[32];
