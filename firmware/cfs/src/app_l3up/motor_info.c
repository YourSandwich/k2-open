/* cfs0 app: the motor info record in words, and the shell command read_motor_info that prints the live one or the one
 * the EEPROM keeps from the last motor block. */
#include "app_l3up.h"

#define MOTOR_BLOCK_ADDR 0x80
#define HUB_BLOCKED_BIT 4

static void value_print(const char *format, float v)
{
    rt_kprintf(format, (int)v, hundredths(v));
}

static void blocked_print(const char *format, uint8_t blocked, int bit)
{
    rt_kprintf(format, blocked >> bit & 1 ? "block" : "noblock");
}

void motor_info_print(const struct motor_info *info)
{
    rt_kprintf("\n===================================\n");
    rt_kprintf("motor info:\n");
    blocked_print("feeder0 %s\n", info->blocked, 0);
    blocked_print("feeder1 %s\n", info->blocked, 1);
    blocked_print("feeder2 %s\n", info->blocked, 2);
    blocked_print("feeder3 %s\n", info->blocked, 3);
    blocked_print("hub %s\n", info->blocked, HUB_BLOCKED_BIT);
    rt_kprintf("slot_id=%d\n", (uint8_t)info->slot);
    value_print("feeder_curr_voltage=%d.%02dV\n", info->feeder_voltage);
    value_print("feeder_thrust_voltage=%d.%02dV\n", info->feeder_thrust_voltage);
    value_print("feeder_resistance_voltage=%d.%02dV\n", info->feeder_resistance_voltage);
    rt_kprintf("feeder_target_speed=%d\n", info->feeder_target_speed);
    rt_kprintf("feeder_pid_output=%d\n", info->feeder_pid_output);
    rt_kprintf("feeder_dir=%s\n", info->feeder_dir ? "in" : "out");
    value_print("hub_target_speed=%d.%02drps\n", info->hub_target_speed);
    value_print("hub_curr_speed=%d.%02drps\n", info->hub_curr_speed);
    rt_kprintf("hub_pid_output=%d\n", info->hub_pid_output);
    rt_kprintf("hub_dir=%s\n", info->hub_dir ? "out" : "in");
    rt_kprintf("\n");
}

int read_motor_info(int argc, char **argv)
{
    if (argc > 1) {
        if (strcmp(argv[1], "realtime") == 0) {
            motor_info_print(&g_motor_info);
            return 0;
        }
        if (strcmp(argv[1], "eeprom") == 0) {
            struct motor_info block;
            eeprom_read(MOTOR_BLOCK_ADDR, (uint8_t *)&block, sizeof block);
            motor_info_print(&block);
            return 0;
        }
    }
    rt_kprintf("Usage: \n");
    rt_kprintf("read_motor_info realtime                - read motor info at realtime\n");
    rt_kprintf("read_motor_info eeprom                  - read motor block info from eeprom\n");
    return 0;
}
