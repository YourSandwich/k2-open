/* The motor app's control object, stock's `ctrl` at 0x20000000, and its parts: fields at stock's offsets, named by
 * the parameter table where it names them (mot_023.md "Parameters"), else by their use in 0x8186. GPLv3. */
#ifndef CTRL_H
#define CTRL_H

#include <math.h>
#include <stdint.h>
#include "fhan.h"
#include "pwl.h"

typedef struct Motor Motor;
typedef struct Pid Pid;
typedef struct Leso Leso;
typedef struct Fwc Fwc;
typedef struct Filter Filter;
typedef struct Biquad Biquad;
typedef struct Notch Notch;
typedef struct Dq Dq;
typedef struct Part424 Part424;
typedef struct Td Td;
typedef struct Ctrl Ctrl;

struct Motor {
    uint16_t pole_pairs;
    uint8_t unread_02[0x04 - 0x02];
    float R;
    float L;
    float Ke;
    float f_10;
    float f_14;
    float f_18;
    float f_1c;
    float f_20;
    float f_24;
    float u_scale;
    float f_2c;
    float f_30;
    float f_34;
    float bemf;
    void (*construct)(Motor *self);
    uint8_t (*init)(Motor *self);
    uint8_t unread_44[0x48 - 0x44];
};

struct Fwc {
    uint16_t en;
    uint16_t spd_src;
    uint16_t pole_pairs;
    uint8_t unread_06[0x08 - 0x06];
    float *spd_p;
    float *spd_ffd_src;
    float *spd_fdb_src;
    float wm_base;
    float I_max;
    float phi_e;
    float Ld;
    float iq_max;
    uint8_t unread_28[0x2c - 0x28];
    float iq_in;
    float spd;
    float id_out;
    float iq_out;
    void (*init)(Fwc *self);
    float (*step)(Fwc *self);
};

/* A first-order low-pass. */
struct Filter {
    uint16_t en;
    uint8_t unread_02[0x04 - 0x02];
    float ts;
    float fc;
    float tau;
    float alpha;
    float out_prev;
    float out;
    float in;
    void (*init)(Filter *self);
    float (*fn)(Filter *self, float x);
    void (*reset)(Filter *self);
    void (*rescale)(Filter *self);
};

/* pos, spd, cur and cur_q: 0xcc bytes each (0x85cc copies cur into cur_q whole). The error goes through fal's
 * table, D through d_filter; kc is the back-calculation gain of the anti-windup. */
struct Pid {
    uint16_t en;
    uint16_t bypass;
    float ts;
    float kp;
    float ki;
    float kd;
    float kc;
    float ref_max;
    float i_max;
    float out_max;
    float ref;
    float fdb;
    float out;
    float e;
    float e_prev;
    float kp_w;
    float ki_w;
    float kd_w;
    float p;
    float i;
    float i_state;
    float u;
    float aw;
    float d;
    uint32_t run;
    Filter d_filter;
    Pwl fal;
    uint8_t (*init)(Pid *self);
    float (*step)(Pid *self);
    void (*reset)(Pid *self);
};

/* A second-order section; zeta_b and zeta_a are the numerator's and the denominator's damping in biquad_rescale. */
struct Biquad {
    uint16_t en;
    uint8_t unread_02[0x04 - 0x02];
    float ts;
    float freq;
    float k;
    float zeta_b;
    float zeta_a;
    float x1;
    float x2;
    float y1;
    float y2;
    float x0;
    float y0;
    float b0;
    float b1;
    float b2;
    float a1;
    float a2;
    void (*init)(Biquad *self);
    float (*fn)(Biquad *self, float x);
    void (*reset)(Biquad *self);
    void (*rescale)(Biquad *self);
};

/* A bilinear second-order section: the numerator's damping term is ratio times the denominator's, a notch for
 * ratio < 1 (the three speed-loop instances have 0.5). */
struct Notch {
    uint16_t en;
    uint8_t unread_02[0x04 - 0x02];
    float ts;
    float freq;
    float freq_d;
    float ratio;
    float w;
    float w_d;
    float x1;
    float x2;
    float y1;
    float y2;
    float x0;
    float y0;
    float b0;
    float b1;
    float b2;
    float a1;
    float a2;
    void (*init)(Notch *self);
    float (*fn)(Notch *self, float x);
    void (*reset)(Notch *self);
    void (*rescale)(Notch *self);
};

/* The dq transform part at ctrl+0x5e0. */
struct Dq {
    float scale;
    float ud;
    float uq;
    float theta;
    float ualpha;
    float ubeta;
    uint8_t unread_18[0x24 - 0x18];
    float ia;
    float ib;
    float id;
    float iq;
    uint32_t mode;
    uint8_t (*init)(Dq *self);
    void (*clarke)(float *alpha, float *beta, float a, float b, float c);
    void (*iclarke)(float *a, float *b, float *c, float alpha, float beta);
    void (*park)(float *d, float *q, float a, float b, float theta);
    void (*ipark)(float *alpha, float *beta, float d, float q, float theta);
    void (*set_mode)(Dq *self, uint32_t mode);
};

/* Parts known only by their slots (0x874e calls their inits). */
struct Part424 {
    uint8_t unread_00[0x4c];
    void (*init)(Part424 *self);
    uint8_t unread_50[0x58 - 0x50];
};

/* A tracking differentiator around Fhan; with wrap set, x1 stays in [0, 2 pi) and the error within +-pi. */
struct Td {
    uint16_t en;
    uint16_t wrap;
    uint16_t keep_step;
    uint8_t unread_06[0x08 - 0x06];
    float kv;
    float ka;
    float ts;
    float h_mult;
    float x1_prev;
    float x1;
    float x2_prev;
    float x2;
    float fh;
    float in;
    float out_x1;
    float out_v;
    float out_a;
    Fhan fhan;
    void (*init)(Td *self);
    float (*step)(Td *self);
    void (*rescale)(Td *self);
};

/* The ADRC's extended state observer: z1..z3 follow y, its rate and the total disturbance; the error goes through
 * fal's two tables, and td predicts the measurement over delay steps. */
struct Leso {
    uint16_t en;
    uint16_t wrap;
    float ts;
    float b0k;
    float b0;
    float z3k;
    float wp;
    float ws;
    float wd;
    float delay;
    float e;
    float beta1;
    float beta2;
    float beta3;
    float z1_prev;
    float z2_prev;
    float z3_prev;
    float u;
    float y;
    float z1;
    float z2;
    float z3;
    Pwl fal1;
    Pwl fal2;
    Td td;
    void (*init)(Leso *self);
    void (*step)(Leso *self);
    void (*reset)(Leso *self, float z1, float z2, float z3);
    void (*rescale)(Leso *self);
};

struct Ctrl {
    Motor *motor;
    uint16_t enabled;
    uint16_t spd_ffd_en;
    uint16_t en_ffd_idiq;
    uint16_t en_ffd_uduq;
    uint16_t ffd_speed_sel;
    uint16_t pos_wrap_en;
    int32_t pos_counts;
    float *ffd_speed;
    uint8_t unread_18[0x20 - 0x18];
    float *pos_src;
    float *spd_src;
    float ts;
    float ts_cur;
    float ts_30;
    float ts_34;
    float spd_ffd_max;
    float iq_ffd_max;
    float u_ffd_max;
    uint8_t unread_44[0x48 - 0x44];
    float R;
    float L;
    float pos_ref_in;
    float spd_ffd;
    float iq_dist_in;
    uint8_t unread_5c[0x64 - 0x5c];
    float ud_add;
    float uq_add;
    float leso_y_in;
    float aux_in;
    float theta;
    uint8_t unread_78[0x7c - 0x78];
    float ia_in;
    float ib_in;
    float pos_ref_add;
    float spd_ref_add;
    float id_ref_add;
    float iq_ref_add;
    float ud_add2;
    float uq_add2;
    float theta_add;
    uint8_t unread_a0[0xa8 - 0xa0];
    float spd_ffd_out;
    float id_ffd;
    float iq_ffd;
    float ud_ffd;
    float uq_ffd;
    float pos_fdb;
    float spd_fdb;
    uint8_t unread_c4[0xdc - 0xc4];
    float iq_dist;
    uint8_t unread_e0[0xe4 - 0xe0];
    uint32_t theta_en;
    uint32_t mode;
    uint32_t pos_src_sel;
    uint32_t spd_src_sel;
    Pid pos;
    Pid spd;
    Pid cur;
    Pid cur_q;
    Part424 part_424;
    Leso leso;
    Dq dq;
    Fwc fwc;
    Filter aux_filter;
    Filter iaib_filter[2];
    Biquad spd_out_filter;
    Biquad z3_filter;
    Td td;
    Notch spd_filter[3];
    void (*construct)(Ctrl *self);
    void (*init)(Ctrl *self);
    void (*foc_step)(Ctrl *self);
    void (*foc_reset)(Ctrl *self);
    uint8_t (*setup)(Ctrl *self);
};

/* The clamp stock inlines at every reference: below -max gives -max, else fminf with max. */
static inline float limitf(float x, float max)
{
    return x < -max ? -max : fminf(x, max);
}

float fwc_step(Fwc *self);
void fwc_init(Fwc *self);
void dq_clarke(float *alpha, float *beta, float a, float b, float c);
void dq_iclarke(float *a, float *b, float *c, float alpha, float beta);
void dq_set_mode(Dq *self, uint32_t mode);
void dq_park(float *d, float *q, float a, float b, float theta);
void dq_ipark(float *alpha, float *beta, float d, float q, float theta);
uint8_t dq_init(Dq *self);
float filter_fn(Filter *self, float x);
void filter_reset(Filter *self);
void filter_rescale(Filter *self);
void filter_init(Filter *self);
float notch_fn(Notch *self, float x);
void notch_reset(Notch *self);
void notch_rescale(Notch *self);
void notch_init(Notch *self);
void td_rescale(Td *self);
float td_step(Td *self);
void td_init(Td *self);
float pid_step(Pid *self);
void pid_reset(Pid *self);
uint8_t pid_init(Pid *self);
void leso_reset(Leso *self, float z1, float z2, float z3);
void leso_rescale(Leso *self);
void leso_step(Leso *self);
void leso_init(Leso *self);
float biquad_step(Biquad *self, float x);
void biquad_reset(Biquad *self);
void biquad_rescale(Biquad *self);
void biquad_init(Biquad *self);
void motor_construct(Motor *self);
uint8_t motor_init(Motor *self);
void ctrl_construct(Ctrl *self);
void ctrl_foc_step(Ctrl *self);
void ctrl_foc_reset(Ctrl *self);
void ctrl_init(Ctrl *self);
uint8_t ctrl_setup(Ctrl *self);

#endif
