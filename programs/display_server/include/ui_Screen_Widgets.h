/* Every pop-up: faults with their buttons (dialogs), questions, progress, the rating after a print: display-server
 * 1.1.8.0's k1_horizontal_ui/ui_Screen_Widgets.c, by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_WIDGETS_H
#define UI_SCREEN_WIDGETS_H

#include <stdbool.h>
#include <stddef.h>

#include "lvgl/lvgl.h"

/* What a question does when one of its two buttons is pressed. */
typedef void (*MsgboxAction)(void);

/* The dialog of a fault: which texts and buttons a number gets. */
typedef struct {
    char title[0x40];
    char text[400];
    char buttons[3][0x40]; /* 0x1d0 */
    char url[0x100];       /* 0x290: of the QR code */
    int code;
    unsigned int level;    /* 1 warning, 2 and 3 fault */
    bool isKnown;
} ErrorInfo;
_Static_assert(sizeof(ErrorInfo) == 0x39c, "stock size");

void KeepSideBarOff(void);                                     /* 0x108d80: when the next message closes */
void BlockSideBar(bool block);                                 /* 0x108da8: a page that shows no buttons at the left */
void CreateMsgbox(void);                                       /* 0x108ddc */
/* a short message for `time` ms; 0 until it is closed */
void ShowMsgbox(const char *text, const void *picture, unsigned int time, lv_obj_t *screen); /* 0x109220 */
void BlockSideBarByDialog(bool block);                         /* 0x109508 */
void SetMsgboxPictureColor(lv_color_t color);                  /* 0x10953c */
void SetMsgboxClosed(void (*closed)(void));                    /* 0x1095a8: called once after the time */
void CancelMsgbox(void);                                       /* 0x1095d8 */
void RestartWithoutUpload(void);                                /* 0x109734: no caller */
void CloseFault(void);                                         /* 0x109814: no caller */
void ShowWaiting(bool on);                                     /* 0x1098b4: the turning circle over a page */
void SetWaitingPos(short x, short y);                          /* 0x109dd8 */
void FitLabel(lv_obj_t *label, const lv_font_t *font, int letterSpace, int lineSpace, int maxWidth,
              unsigned char flags);                            /* 0x109e50: the size its text needs */
void FitButton(lv_obj_t *button, lv_obj_t *label, int padX, int padY, int minWidth, int minHeight); /* 0x109ecc */
void ShowFaultReported(const char *title, const char *order, const char *uploadTime, const char *qrcode); /* 0x10ab9c */
int CloseFaultReported(void);                                  /* 0x10ad18: no caller */
void ShowUploadLogState(int state, int percent, const char *serial); /* 0x10adf8 */
void ShowWifiConnect(lv_obj_t *screen, const char *ssid, bool known); /* 0x10b28c: the keyboard for a password */
bool IsAppraisalMsgboxShown(void);                             /* 0x10c268 */
void CreateAppraisalMsgbox(void);                              /* 0x10c2ac: what was wrong with a print */
void CreatePrintCompletedMsg(void);                            /* 0x10d564 */
/* what 1 completed, 2 canceled */
void ShowPrintCompletedMsg(int what, const char *time, const char *used, const void *picture, int fault,
                           lv_event_cb_t left, lv_event_cb_t right); /* 0x10e654 */
void ClosePrintCompletedMsg(void);                             /* 0x10edc4 */
void ShowPrivacyMsgbox(const char *text, const char *left, const char *right, lv_event_cb_t leftPressed,
                       lv_event_cb_t rightPressed);            /* 0x10ef3c */
void EnterPrivacyPage(void);                                   /* 0x10f5a4 */
void PrivacyNothing(void);                                     /* 0x10f5e8: empty, no caller */
void TipsUserGoToLevel(void);                                  /* 0x10f654: after an update */
void ShowNewPrivacyPolicy(void);                               /* 0x10f6f8: once */
unsigned char HasNewPrivacyPolicy(void);                       /* 0x10f71c */
void ShowPrivacyUpdate(void);                                  /* 0x10f8d8: the question itself */
void ShowSelftestMsgbox(const char *title, const char *text, const char *left, const char *right,
                        const MsgboxAction *actions);          /* 0x10ffb8: a question with two buttons */
void CloseSelftestMsgbox(void);                                /* 0x1110e0 */
void CreateSideBar(void);                                      /* 0x1115f0: the five buttons at the left */
void HideSideBar(void);                                        /* 0x111d40 */
void ShowSideBar(void);                                        /* 0x111da0: unless one of the blocks holds */
void BlockSideBarBySettings(void);                             /* 0x111eb8 */
void FreeSideBarFromSettings(void);                            /* 0x111ee0 */
void ShowSideBarMaintenance(bool due);                         /* 0x111f08: the red point */
void SelectSideBar(int page);                                  /* 0x111f80: 0 to 4 */
int ShowErrorMsgbox(ErrorInfo info);                           /* 0x112364: always 0 */
bool FreeErrorMsgbox(lv_obj_t ***msgbox);                      /* 0x11330c: no caller */
/* a fault: picks text and buttons, tells master-server */
void EnterErrorMsgbox(int code, int k1Code, const char *text); /* 0x1140e4 */
ErrorInfo GetErrorInfo(int code, const char *text);            /* 0x114a38 */
int GetFaultName(char *name, int size, int code, bool withCode);    /* 0x11c814: "CM2798"; -1 without */
int CountOpenErrors(void);                                     /* 0x11f750 */
int GetFaultLevel(int code);                                   /* 0x11f774: 1 warning, 2 fault */

#endif
