/* Styles and the nine sizes of the font out of the printer's file: display-server 1.1.8.0's custom/mystyle.c, by
 * stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef MYSTYLE_H
#define MYSTYLE_H

#include "lvgl/lvgl.h"

extern lv_ft_info_t lv_font14;  /* 0x2079504 */
extern lv_ft_info_t lv_font32;  /* 0x2079520 */
extern lv_style_t style_text26; /* 0x207955c: white text on grey */
extern lv_style_t style_box;    /* 0x207956c: dark, round, half open */
extern lv_ft_info_t lv_font30;  /* 0x207958c */
extern lv_ft_info_t lv_font24;  /* 0x20795c0 */
extern lv_ft_info_t lv_font18;  /* 0x20795ec */
extern lv_ft_info_t lv_font25;  /* 0x2079600 */
extern lv_ft_info_t lv_font22;  /* 0x207962c */
extern lv_ft_info_t lv_font20;  /* 0x2079690 */
extern lv_ft_info_t lv_font28;  /* 0x20796ac */

void MyStyleInit(void); /* 0x4b2cc */

#endif
