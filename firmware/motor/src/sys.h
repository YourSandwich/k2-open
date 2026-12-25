/* The motor app's central object, stock's `sys` at 0x20001e98, 0xa80 B: fields at stock's offsets, added as the
 * functions that use them are written (notes/boards/mot_023.md, "Software structure"). GPLv3. */
#ifndef SYS_H
#define SYS_H

#include <stdint.h>
#include "alarm.h"
#include "bytes.h"
#include "mcu.h"
#include "pulse.h"
#include "svpwm.h"

typedef struct Sys Sys;

/* One entry of the 10-deep control trace; stock keeps it 2-aligned, so each word is written as two halves. */
typedef struct __attribute__((packed, aligned(2))) {
    float meas;
    float fdb;
    float ref;
    float aux;
} Trace;

/* One entry of the command table, set by cmd_set (sys+0xa2c) from the registry 0x60b0. */
typedef struct {
    char code;
    char flag;
    const char *name;
    const char *text_8;
    const char *text_c;
    void (*handler)(Sys *self, void *arg); /* arg: the text shell's words or the frame's rx bytes (0xd596) */
} Cmd;

/* What the stall handler (sys+0x9f8) keeps of the moment it ran; stock writes the 4-byte values byte by byte. */
typedef struct __attribute__((packed)) {
    uint32_t bit;
    uint8_t id_1e[8];
    float elec_offset;
    int16_t phase_order_invert;
    float elec_offset_err_deg;
    int32_t pos;
    int32_t pos_prev;
    uint8_t angle_mech[4];
    uint8_t spd_meas[4];
    uint8_t spd_fdb_abs[4];
    uint8_t id_abs[4];
    uint8_t iq_abs[4];
    uint8_t vbus_V[4];
    uint8_t mcu_temp[4];
    uint8_t pos_e_abs[4];
    uint8_t pulse_delta_abs[4];
    uint8_t limit[4];
    uint8_t unread_46[4];
} StallRec;

/* What the protection record (sys+0x9f4) keeps of an event; stock writes most values byte by byte. */
typedef struct __attribute__((packed)) {
    uint32_t bit;
    uint8_t id_1e[8];
    float elec_offset;
    int16_t phase_order_invert;
    float elec_offset_err_deg;
    uint8_t pos[8];
    uint8_t angle_mech[4];
    uint8_t spd_meas[4];
    uint8_t spd_fdb[4];
    uint8_t id[4];
    uint8_t iq[4];
    uint8_t vbus_V[4];
    uint8_t mcu_temp[4];
    uint8_t pos_e[4];
    uint8_t pulse_delta[4];
    uint8_t value[8];
} ProtRec;

struct Sys {
    struct Motor *motor;
    struct Ctrl *ctrl;
    struct Drv *drv;
    struct Enc *enc;
    Mcu *mcu;
    struct Store *store;
    struct Logger *logger;
    uint8_t bus_addr;
    uint8_t enc_reg_checked;
    uint8_t id_1e[8];
    uint16_t version_req;
    uint16_t boot_key;
    uint16_t system_startup_delay_ms;
    uint16_t use_default_param;
    uint16_t singleturn_control_mode;
    uint16_t flash_key_write_retries_num;
    uint16_t emergency_pin_mode;
    uint16_t stall_mode;
    uint16_t cmd_count;
    uint16_t help_list_on;
    uint16_t help_list_idx;
    uint16_t help_show_on;
    uint16_t help_show_idx;
    uint16_t stalled;
    uint16_t u16_42;
    uint16_t speed_idx;
    uint16_t stage;
    uint16_t eo_samples;
    uint16_t u16_4a;
    uint16_t eo_sample_ms;
    uint8_t unread_04e[0x52 - 0x4e];
    uint16_t task_steps;
    uint16_t tim1_steps;
    uint16_t task_due;
    uint8_t unread_058[0x5a - 0x58];
    int16_t phase_order_invert;
    int16_t i16_5c;
    uint8_t unread_05e[0x60 - 0x5e];
    uint32_t u32_60;
    uint32_t u32_64;
    uint8_t unread_068[0x6c - 0x68];
    uint32_t task_count;
    uint8_t unread_070[0x78 - 0x70];
    uint32_t u32_78;
    int32_t eo_points;
    uint32_t u32_80;
    int32_t pos;
    int32_t pos_prev;
    uint8_t unread_08c[0x98 - 0x8c];
    int32_t pos_hist[10];
    float motion_dir;
    float ud_cal_set;
    float encoder_calibtate_official_ud_cal_set;
    float elec_angle_calibration_standar_deg;
    float pulse_angle;
    float ref_v;
    float ref_a;
    float ualpha_add;
    float ubeta_add;
    uint8_t unread_0e4[0xec - 0xe4];
    float elec_offset_err_deg;
    float angle_mech;
    uint8_t unread_0f4[0xf8 - 0xf4];
    float angle_elec;
    uint8_t unread_0fc[0x100 - 0xfc];
    float spd_meas;
    uint8_t unread_104[0x11c - 0x104];
    float counts_per_elec;
    float elec_rad_per_count;
    float rad_per_count;
    float speed_per_count;
    float elec_offset;
    float stall_cur_A;
    float stall_pos_err_rad;
    float f_138;
    float pwm_period_s;
    float period_140_s;
    float period_144_s;
    float task_period_s;
    union {
        uint16_t all;
        struct {
            uint16_t mcu_ok : 1;
            uint16_t encoder_ok : 1;
            uint16_t driver_ok : 1;
            uint16_t motor_ok : 1;
            uint16_t controller_ok : 1;
            uint16_t comm_ok : 1;
            uint16_t adc_offset_ok : 1;
            uint16_t init_done : 1;
            uint16_t b8 : 1;
            uint16_t b9 : 1;
            uint16_t rest : 6;
        } bit;
    } status;
    uint8_t unread_14e[0x150 - 0x14e];
    uint8_t rl_phase;
    uint8_t unread_151;
    uint16_t rl_n;
    uint16_t rl_win;
    uint16_t rl_rest;
    uint16_t rl_verbose;
    uint16_t rl_reply;
    uint16_t rl_start;
    uint16_t rl_done;
    uint16_t rl_err;
    uint16_t rl_state;
    uint16_t rl_idx;
    uint8_t unread_166[0x168 - 0x166];
    uint16_t rl_stable;
    uint16_t rl_tick;
    float *rl_cur;
    float *rl_diff;
    float rl_t_final;
    float rl_td;
    float rl_tr;
    uint8_t unread_180[0x184 - 0x180];
    float rl_ts;
    uint8_t unread_188[0x18c - 0x188];
    float rl_i_final;
    float rl_tc;
    float rl_R;
    float rl_L;
    float rl_u;
    float rl_R_min;
    float rl_R_max;
    float rl_L_min;
    float rl_L_max;
    float rl_settle_max;
    float period_1b4_s;
    float f_1b8[5];
    uint8_t unread_1cc[0x1d4 - 0x1cc];
    uint8_t ident_on;
    uint8_t ident_done;
    uint8_t ident_err;
    uint8_t ident_step;
    uint16_t ident_auto;
    uint16_t ident_save;
    uint16_t ident_verbose;
    uint16_t ident_reply;
    float ident_R_a;
    float ident_R_b;
    float ident_L_a;
    float ident_L_b;
    float ident_r_diff;
    float ident_r_diff_max_pct;
    uint8_t unread_1f8[0x1fc - 0x1f8];
    uint16_t zazen_en;
    uint8_t unread_1fe[0x200 - 0x1fe];
    uint32_t zazen_trigger_count;
    uint32_t zazen_count;
    float zazen_period_s;
    float zazen_trigger_time_s;
    float f_210;
    float zazen_gain_spd_kp;
    float zazen_gain_spd_ki;
    float zazen_gain_cur_kp;
    float zazen_gain_cur_ki;
    int16_t eo_turned;
    uint16_t eo_pass;
    int32_t eo_max;
    int32_t eo_min;
    int32_t eo_range;
    float eo_max_deg;
    float eo_min_deg;
    float eo_err_deg;
    float eo_avg_deg;
    float eo_max_pulse;
    float eo_min_pulse;
    float eo_err_pulse;
    float eo_avg_pulse;
    uint32_t fw_version;
    const char *build_date;
    Cmd cmds[20];
    Alarm protect;
    Bytes comm;
    Svpwm svpwm;
    Pulse pulse;
    ProtRec prot_rec;
    StallRec stall_rec;
    uint16_t trace_idx;
    Trace trace_pos[10];
    Trace trace_spd[10];
    uint8_t unread_9ce[0x9d0 - 0x9ce];
    void (*construct)(Sys *self);
    void (*cmd_register)(Sys *self);
    void (*task)(Sys *self);
    void (*pwm_update)(Sys *self);
    void (*enable_poll)(Sys *self);
    void (*stall_check)(Sys *self);
    void (*protect_check)(Sys *self, uint16_t id);
    void (*err_check)(Sys *self, uint16_t id);
    void (*protect_poll)(Sys *self);
    void (*protect_record)(Sys *self, uint16_t bit);
    void (*stall_handler)(Sys *self, float limit);
    void (*trace)(Sys *self);
    void (*parse_frame)(Sys *self);
    void (*clear_flags)(Sys *self);
    void (*reboot)(Sys *self);
    void (*foc_cycle)(Sys *self);
    void (*control_switch)(Sys *self, uint16_t on);
    void (*rebuild)(Sys *self);
    void (*phase_order_detect)(Sys *self, uint16_t verbose);
    void (*enc_calibrate)(Sys *self, uint16_t verbose, uint16_t reply);
    void (*enc_reg_check)(Sys *self, uint16_t verbose, uint16_t reply);
    void (*help_list)(Sys *self);
    void (*help_show)(Sys *self);
    void (*cmd_set)(Sys *self, uint16_t i, uint8_t code, uint8_t flag, const char *name, const char *text_8,
                    const char *text_c, void (*handler)(Sys *self, void *arg));
    void (*rl_measure)(Sys *self);
    void (*motor_ident)(Sys *self);
    void (*version_print)(Sys *self);
    void (*zazen_poll)(Sys *self);
    void (*zazen_apply)(Sys *self, uint16_t on);
    void (*reply_send)(Sys *self);
    void (*control_step)(Sys *self);
    void (*exti_step)(Sys *self);
    void (*dir_sample)(Sys *self);
    void (*params_load)(Sys *self);
    uint8_t (*elec_offset_calibrate)(Sys *self, uint16_t verbose, uint16_t reply);
    uint8_t (*frame_poll)(Sys *self);
    uint8_t (*init)(Sys *self);
    uint8_t unread_a64[0xa68 - 0xa64];
    uint8_t (*adc_cal)(Sys *self);
    float (*enc_elec_angle)(Sys *self);
    float (*mech_angle)(Sys *self);
    float (*elec_angle)(Sys *self);
    float (*speed)(Sys *self);
    uint8_t (*calib_valid)(Sys *self);
};

/* volatile as in stock: its fields are read through the materialised address, never as sys+offset. */
extern volatile Sys sys;

void sys_construct(Sys *self);

/* sys_version_print's line count: 0 idle, 1-46 printing, 47 done. */
extern uint16_t version_line;

/* sys_help_list's step per command: -1 header, 0-49 one command (stock data, starts at -1). */
extern int16_t help_list_step;

/* sys_motor_ident's retries of the phase being measured (0-2). */
extern uint8_t ident_retry;

/* sys_rl_measure's phase: rl_src the current it samples, rl_dst the voltage it steps (ia_in/ualpha_add or B's). */
extern float *rl_src, *rl_dst;

/* sys_help_show's state: step 0-15; text_c goes out help_show_chunk (len / 30) bytes every fifth call. */
extern int16_t help_show_step, help_show_len, help_show_pos, help_show_sub;
extern uint16_t help_show_chunk;

/* The Sys methods (sys_init installs them in this order, stock 0xf148). */
uint8_t sys_init(Sys *self);
void sys_timing_update(Sys *self);
void sys_params_apply(Sys *self);
void sys_cmd_register(Sys *self);
void sys_task(Sys *self);
float sys_enc_elec_angle(Sys *self);
float sys_mech_angle(Sys *self);
float sys_elec_angle(Sys *self);
float sys_speed(Sys *self);
void sys_pwm_update(Sys *self);
void sys_enable_poll(Sys *self);
void sys_stall_check(Sys *self);
void sys_stall_record(Sys *self, float limit);
void sys_protect_check(Sys *self, uint16_t id);
void sys_err_check(Sys *self, uint16_t id);
void sys_protect_poll(Sys *self);
void sys_protect_record(Sys *self, uint16_t bit);
void sys_trace(Sys *self);
uint8_t sys_elec_offset_calibrate(Sys *self, uint16_t verbose, uint16_t reply);
uint8_t sys_frame_poll(Sys *self);
void sys_parse_frame(Sys *self);
void sys_clear_flags(Sys *self);
void sys_reboot(Sys *self);
void sys_foc_cycle(Sys *self);
void sys_control_switch(Sys *self, uint16_t on);
void sys_rebuild(Sys *self);
void sys_phase_order_detect(Sys *self, uint16_t verbose);
void sys_enc_calibrate(Sys *self, uint16_t verbose, uint16_t reply);
void sys_enc_reg_check(Sys *self, uint16_t verbose, uint16_t reply);
uint8_t sys_adc_cal(Sys *self);
void sys_help_list(Sys *self);
void sys_help_show(Sys *self);
void sys_cmd_set(Sys *self, uint16_t i, uint8_t code, uint8_t flag, const char *name, const char *text_8,
                 const char *text_c, void (*handler)(Sys *self, void *arg));
void sys_rl_measure(Sys *self);
void sys_motor_ident(Sys *self);
void sys_version_print(Sys *self);
void sys_zazen_poll(Sys *self);
void sys_zazen_apply(Sys *self, uint16_t on);
void sys_reply_send(Sys *self);
void sys_control_step(Sys *self);
void sys_exti_step(Sys *self);
void sys_dir_sample(Sys *self);
void sys_params_load(Sys *self);
uint8_t sys_calib_valid(Sys *self);

#endif
