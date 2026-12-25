/* The motor app's alarm object (our name; fields at stock's offsets, named by their use in 0x7e16-0x80c0): two bit
 * sets with their name tables, "EncoderMutation" and on (0x1b3a4) and "CommunicationErr" and on (0x1b764). GPLv3. */
#ifndef ALARM_H
#define ALARM_H

#include <stdint.h>

typedef struct Alarm Alarm;

struct Alarm {
    const char (*alarm_names)[30];
    const char (*err_names)[25];
    uint16_t report_en;
    uint16_t report_mode;
    int32_t limit_counts_0c;
    int32_t limit_counts_10;
    uint32_t mask_14;
    uint32_t mask_18;
    uint32_t overcurrent_count;
    uint32_t limit_20;
    uint32_t overcurrent_clear_count;
    uint32_t limit_28;
    uint32_t speed_over_count;
    uint32_t limit_30;
    uint32_t pos_tracking_count;
    uint32_t limit_38;
    uint32_t alarm_raw;
    uint32_t alarm;
    uint32_t alarm_prev;
    uint32_t err_code_backup;
    uint32_t err_raw;
    uint32_t err;
    uint32_t err_prev;
    uint32_t warning_code_backup;
    float ctrl_period_s;
    float limit_turns_60;
    float limit_turns_64;
    float peak_overcurrent_A;
    float continuous_overcurrent_A;
    float continuous_overcurrent_time_s;
    float continuous_overcurrent_clear_time_s;
    float speed_over_limit_rad_s;
    float speed_over_limit_time_s;
    float limit_80;
    float limit_84;
    float limit_88;
    float pos_tracking_error_maximum_rad;
    float pos_tracking_error_time_s;
    float power_voltage_min;
    float mcu_temp_max;
    uint16_t version;
    uint8_t unread_9e[0xa0 - 0x9e];
    const char *build_date;
    void (*init)(Alarm *self);
    void (*report)(Alarm *self);
    void (*report_err)(Alarm *self);
    void (*clear)(Alarm *self, uint32_t bits);
    void (*clear_err)(Alarm *self, uint32_t bits);
    void (*set)(Alarm *self, uint32_t bits);
    void (*set_err)(Alarm *self, uint32_t bits);
    void (*rescale)(Alarm *self);
    void (*print)(Alarm *self, uint32_t bits);
    void (*print_err)(Alarm *self, uint32_t bits);
};

extern const char alarm_name_tab[32][30];
extern const char err_name_tab[3][25];

void alarm_clear(Alarm *self, uint32_t bits);
void alarm_clear_err(Alarm *self, uint32_t bits);
void alarm_set(Alarm *self, uint32_t bits);
void alarm_set_err(Alarm *self, uint32_t bits);
void alarm_rescale(Alarm *self);
void alarm_print(Alarm *self, uint32_t bits);
void alarm_print_err(Alarm *self, uint32_t bits);
void alarm_report(Alarm *self);
void alarm_report_err(Alarm *self);
void alarm_init(Alarm *self);

#endif
