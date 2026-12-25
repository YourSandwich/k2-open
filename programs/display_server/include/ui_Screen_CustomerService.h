/* Report a fault, wiki, support, the maintenance pages, the list of faults: display-server 1.1.8.0's
 * k1_horizontal_ui/ui_Screen_CustomerService.c, by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_CUSTOMERSERVICE_H
#define UI_SCREEN_CUSTOMERSERVICE_H

#include <stdbool.h>

#include "lvgl/lvgl.h"

extern lv_obj_t *ui_Screen_CustomerService; /* 0x137b17c */

void ui_Screen_CustomerService_screen_init(void);       /* 0x6725c */
void CustomerServiceLoad(void);                         /* 0x6dbfc */
void CustomerServiceShowLanguage(void);                 /* 0x6dcb0 */
void CustomerServiceShowUpload(int state, int percent, const char *serial); /* 0x6e654: the log goes to Creality */
void ShowFaultHistory(bool openOnly, lv_obj_t *list);   /* 0x6e688: openOnly: those not dealt with */
void ShowLogCompressed(int percent); /* 0x6eacc: to whoever waits: here, first start, page of the log */
void CloseMaintenanceTip(void);                         /* 0x708e8 */
void ShowMaintenanceTip(const char *title, const char *text, lv_event_cb_t done, lv_event_cb_t later); /* 0x70950 */
void CustomerServiceShowRoutineDue(bool due);           /* 0x70c6c: red points beside four buttons */
void CustomerServiceShowPartsDue(bool due);             /* 0x70ce4 */
void CustomerServiceShowCfsPartsDue(bool due);          /* 0x70d5c */
void CustomerServiceShowMaintenanceDue(bool due);       /* 0x70dd4 */
void CustomerServiceShowNozzleDiameter(float diameter); /* 0x70e4c */

/* nothing in stock's program calls these */
void CustomerServiceCloseQuestion(void);                        /* 0x65bdc */
void CustomerServiceUploadLog(void);                            /* 0x65bf8 */
void CustomerServiceOpenLogs(void);                             /* 0x6f65c */

#endif
