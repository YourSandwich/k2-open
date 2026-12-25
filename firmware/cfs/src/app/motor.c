/* cfs0 app: the command flags, the reverse-detooth flags and the slot cycle beside the motor-block timer. */
#include "app.h"

void cmd_flags_init(void)
{
    g_cmd_flags.frame = 0;
    g_cmd_flags.at_01 = 0;
    g_cmd_flags.reply_off = 0;
    g_cmd_flags.at_03 = 0;
    g_cmd_flags.motor_block = 0;
    g_cmd_flags.at_05 = 0;
    g_cmd_flags.at_07 = 0;
    g_cmd_flags.at_08 = 0;
    g_cmd_flags.at_06 = 0;
}

void detooth_at_01_clear(void *parameter)
{
    (void)parameter;
    g_detooth.at_01 = 0;
}

uint8_t cycle4_next(uint8_t index)
{
    return index < 3 ? index + 1 : 0;
}

void reverse_detooth_disarm(void)
{
    g_detooth.armed = 0;
}

uint8_t detooth_at_02_is_1(void)
{
    return g_detooth.at_02 == 1;
}
