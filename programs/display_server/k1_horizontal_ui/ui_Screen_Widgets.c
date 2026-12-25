/* Every pop-up: short messages, questions, faults with their help, the rating after a print, the buttons at the left.
 * display-server 1.1.8.0's ui_Screen_Widgets.c (0x108be8-0x11fe00), 1:1 reference. GPLv3. */
#include "ui_Screen_Widgets.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>
#include <json-c/json.h>

#include "commu_thread.h"
#include "custom.h"
#include "data_tracking.h"
#include "DiskInfo.h"
#include "FileManager.h"
#include "language.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "lvgl_horizontal_screen_interface.h"
#include "multiColor.h"
#include "mystyle.h"
#include "SaveFile.h"
#include "ServerMessage.h"
#include "ShareState.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_screen_AxisMove.h"
#include "ui_Screen_CustomerService.h"
#include "ui_screen_multi_color_box.h"
#include "ui_screen_multi_color_common.h"
#include "ui_Screen_OFF.h"
#include "ui_screen_PrintHome.h"
#include "ui_Screen_SelftestAll.h"
#include "ui_Screen_Settings.h"
#include "ui_Screen_Updateversion.h"

/* Stock has functions with a result that end without one. */
#pragma GCC diagnostic ignored "-Wreturn-type"

static Page pageBeforePrivacy = PAGE_NONE;
static bool isSideBarKeptOff;
static bool isSideBarBlocked;
static bool isBlockedBySettings;
static bool isBlockedByDialog;
static int openErrors;
static void *unused1 __attribute__((unused));
static ErrorInfo shownError;
static lv_obj_t *waitingGif;
static bool hasNewPrivacyPolicy;
static bool isWaiting;
static lv_obj_t *privacyUpdate;
static lv_obj_t *errorMsgbox;
static lv_obj_t *errorPanel;
static lv_obj_t *errorTitle;
static lv_obj_t *errorPicture;
static lv_obj_t *errorText;
static lv_obj_t *errorQrcode;
static lv_obj_t *errorButton1;
static lv_obj_t *errorButton2;
static lv_obj_t *errorButton3;
static void *unused2 __attribute__((unused));
static MsgboxAction questionActions[2];
static void (*msgboxClosed)(void);
static uint32_t waitingSince;
static uint32_t appraisedPrint;
static lv_obj_t *appraisalMsgbox;
static lv_obj_t *appraisalTitle;
static lv_obj_t *appraisalThanks;
static lv_obj_t *appraisalReasons;
static lv_obj_t *buttonYes;
static lv_obj_t *labelYes;
static lv_obj_t *buttonNo;
static lv_obj_t *labelNo;
static lv_obj_t *buttonSubmit;
static lv_obj_t *labelSubmit;
static lv_obj_t *reasons[4];
static lv_obj_t *completedMsgbox;
static lv_obj_t *completedPicture;
static lv_obj_t *completedTitle;
static lv_obj_t *completedTime;
static lv_obj_t *completedUsed;
static lv_obj_t *buttonPrintAgain;
static lv_obj_t *completedOK;
static lv_obj_t *labelRateUs;
static lv_obj_t *labelCompletedOK;
static lv_obj_t *labelPrintAgain;
static void *unused3 __attribute__((unused));
static int selectedPage;
static unsigned int restartTimer;
lv_obj_t *questionLeft;
lv_obj_t *sideBar;
lv_obj_t *reportedPanel;
lv_obj_t *reportedOrder;
lv_obj_t *maintenancePoint;
void *widgetsUnused4;
lv_obj_t *labelReportedOK;
lv_obj_t *reportedMail;
lv_obj_t *questionPanel;
lv_obj_t *msgboxPicture;
lv_obj_t *reportedTitle;
lv_obj_t *questionRight;
lv_timer_t *msgboxTimer;
lv_obj_t *reportedPhoto;
lv_obj_t *reportedQrcode;
lv_obj_t *questionTitle;
lv_obj_t *faultReported;
lv_obj_t *widgetsMsgbox;
lv_obj_t *msgboxPanel;
lv_obj_t *questionText;
lv_obj_t *waiting;
lv_obj_t *reportedScan;
lv_obj_t *labelQuestionLeft;
lv_obj_t *msgboxText;
void *widgetsUnused5;
lv_obj_t *reportedTime;
lv_obj_t *labelQuestionRight;
lv_obj_t *reportedOK;
lv_obj_t *question;

static void ui_event_reportedOK(lv_event_t *e);
static void ui_event_question(lv_event_t *e);
static void ui_event_helpOK(lv_event_t *e);
static void HideErrorMsgbox(void);
static void ui_event_errorBackground(lv_event_t *e);
static void ui_event_errorButton(lv_event_t *e);

static void MsgboxTimeout(lv_timer_t *timer)
{
    (void)timer;
    CancelMsgbox();
    if (msgboxClosed != NULL) {
        msgboxClosed();
        msgboxClosed = NULL;
    }
    lv_timer_pause(msgboxTimer);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:161", "cancle the msgbox.");
}

void KeepSideBarOff(void)
{
    isSideBarKeptOff = true;
}

void BlockSideBar(bool block)
{
    isSideBarBlocked = block;
}

void CreateMsgbox(void)
{
    widgetsMsgbox = lv_obj_create(lv_layer_top());
    lv_obj_set_width(widgetsMsgbox, 800);
    lv_obj_set_height(widgetsMsgbox, 480);
    lv_obj_clear_flag(widgetsMsgbox, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(widgetsMsgbox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(widgetsMsgbox, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(widgetsMsgbox, 180, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(widgetsMsgbox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(widgetsMsgbox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(widgetsMsgbox, LV_OBJ_FLAG_HIDDEN);
    msgboxPanel = lv_obj_create(widgetsMsgbox);
    lv_obj_set_width(msgboxPanel, 480);
    lv_obj_set_height(msgboxPanel, 30);
    lv_obj_clear_flag(msgboxPanel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(msgboxPanel, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_radius(msgboxPanel, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(msgboxPanel, lv_color_hex(0x36383C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(msgboxPanel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(msgboxPanel, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(msgboxPanel, lv_color_hex(0x434549), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(msgboxPanel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    msgboxPicture = lv_img_create(msgboxPanel);
    lv_obj_set_width(msgboxPicture, 30);
    lv_obj_set_height(msgboxPicture, 30);
    lv_obj_align(msgboxPicture, LV_ALIGN_LEFT_MID, 20, 0);
    lv_obj_add_flag(msgboxPicture, LV_OBJ_FLAG_ADV_HITTEST);
    msgboxText = lv_label_create(msgboxPanel);
    lv_obj_set_width(msgboxText, 420);
    lv_obj_set_height(msgboxText, LV_SIZE_CONTENT);
    lv_obj_align(msgboxText, LV_ALIGN_LEFT_MID, 60, 0);
    lv_label_set_long_mode(msgboxText, LV_LABEL_LONG_WRAP);
    lv_label_set_text(msgboxText, "");
    lv_obj_set_style_text_color(msgboxText, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(msgboxText, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(msgboxText, true);
    msgboxTimer = lv_timer_create(MsgboxTimeout, 1000, NULL);
    lv_timer_pause(msgboxTimer);
}

void ShowMsgbox(const char *text, const void *picture, unsigned int time, lv_obj_t *screen)
{
    (void)screen;
    if (widgetsMsgbox == NULL || lv_layer_top() == NULL) {
        return;
    }
    if (IsScreenOff()) {
        CloseScreenOff();
    }
    HideSideBar();
    lv_obj_set_parent(widgetsMsgbox, lv_layer_top());
    if (lv_obj_has_flag(widgetsMsgbox, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_clear_flag(widgetsMsgbox, LV_OBJ_FLAG_HIDDEN);
    }
    if (picture != NULL) {
        lv_img_set_src(msgboxPicture, picture);
        lv_obj_clear_flag(msgboxPicture, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_width(msgboxText, 420);
        lv_obj_align(msgboxText, LV_ALIGN_LEFT_MID, 60, 0);
        lv_obj_set_style_text_align(msgboxText, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    } else {
        lv_obj_add_flag(msgboxPicture, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_width(msgboxText, 470);
        lv_obj_align(msgboxText, LV_ALIGN_CENTER, 0, 0);
        lv_obj_set_style_text_align(msgboxText, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (text != NULL) {
        lv_label_set_text(msgboxText, text);
        lv_obj_update_layout(msgboxText);
        lv_coord_t height = lv_obj_get_height(msgboxText);
        lv_obj_set_height(msgboxPanel, height + 20);
        lv_obj_update_layout(msgboxPanel);
    }
    if (time != 0) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:262", "reload the timer");
        lv_timer_pause(msgboxTimer);
        lv_timer_set_period(msgboxTimer, time);
        lv_timer_reset(msgboxTimer);
        lv_timer_resume(msgboxTimer);
    } else {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:271", "pause the timer");
        lv_timer_pause(msgboxTimer);
    }
}

void BlockSideBarByDialog(bool block)
{
    isBlockedByDialog = block;
}

void SetMsgboxPictureColor(lv_color_t color)
{
    if (widgetsMsgbox == NULL) {
        return;
    }
    lv_obj_set_style_img_recolor(msgboxPicture, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_recolor_opa(msgboxPicture, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
}

void SetMsgboxClosed(void (*closed)(void))
{
    msgboxClosed = closed;
}

void CancelMsgbox(void)
{
    if (widgetsMsgbox != NULL) {
        lv_obj_add_flag(widgetsMsgbox, LV_OBJ_FLAG_HIDDEN);
    }
    if (msgboxPicture != NULL) {
        lv_obj_set_style_img_recolor_opa(msgboxPicture, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (!isSideBarKeptOff) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:311", "----- cancle_msgbox");
        ShowSideBar();
    }
    isSideBarKeptOff = false;
}

static void RestartTimeout(lv_timer_t *timer)
{
    (void)timer;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:321", "refresh the error page restart button");
    if (!isFirstStart) {
        ChangePage(PAGE_PRINT_HOME);
    }
    lv_obj_set_style_bg_opa(questionLeft, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(questionRight, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(questionLeft, LV_OBJ_FLAG_CLICKABLE);
    CloseSelftestMsgbox();
}

void RestartWithoutUpload(void)
{
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:332", "don't upload and restart");
    SetPrinterItem(UI_SET_RESTART_KLIPPER, 1, "2");
    SetPrinterItem(UI_SET_RESTART_KLIPPER, 1, "1");
    CmdClearFault();
    restartTimer = (unsigned int)lv_timer_create(RestartTimeout, 20000, NULL);
    lv_timer_set_repeat_count((lv_timer_t *)restartTimer, 1);
    lv_obj_set_style_bg_opa(questionLeft, 150, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(questionLeft, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(questionRight, LV_OBJ_FLAG_CLICKABLE);
}

void CloseFault(void)
{
    CloseSelftestMsgbox();
    CmdClearFault();
}

static void WaitingTimeout(lv_timer_t *timer)
{
    (void)timer;
    if (lv_tick_get() - waitingSince < 15000) {
        return;
    }
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:558", "wait anim timeout");
    ShowWaiting(false);
}

static bool IsWaiting(void)
{
    return isWaiting;
}

void ShowWaiting(bool on)
{
    if (lv_layer_top() == NULL) {
        return;
    }
    if (waiting == NULL) {
        waiting = lv_obj_create(lv_layer_top());
        if (waiting == NULL) {
            return;
        }
        lv_obj_set_size(waiting, 800, 480);
        lv_obj_set_style_pad_all(waiting, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(waiting, lv_color_hex(0x050505), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(waiting, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_grad_color(waiting, lv_color_hex(0x050505), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_grad_dir(waiting, LV_GRAD_DIR_VER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(waiting, lv_color_hex(0x2195F6), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(waiting, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_opa(waiting, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_radius(waiting, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
        if (waiting != NULL) {
            lv_obj_add_flag(waiting, LV_OBJ_FLAG_HIDDEN);
        }
        if (lv_layer_top() != NULL) {
            lv_obj_clear_flag(lv_layer_top(), LV_OBJ_FLAG_CLICKABLE);
        }
        waitingGif = lv_gif_create(waiting);
        if (waitingGif == NULL) {
            lv_obj_del(waiting);
            waiting = NULL;
            return;
        }
        lv_obj_set_width(waitingGif, LV_SIZE_CONTENT);
        lv_obj_set_height(waitingGif, LV_SIZE_CONTENT);
        lv_obj_set_align(waitingGif, LV_ALIGN_CENTER);
        lv_gif_set_src(waitingGif, &ui_img_shared_40x40);
        PauseGif(waitingGif);
    }
    lv_timer_t *timer = NULL;
    if (on) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:615", "start wait anim: %d", isWaiting);
        if (isWaiting) {
            waitingSince = lv_tick_get();
            timer = lv_timer_create(WaitingTimeout, 20000, NULL);
            lv_timer_set_repeat_count(timer, 1);
        } else {
            if (waitingGif != NULL) {
                ResumeGif(waitingGif);
            }
            isWaiting = true;
            if (waiting != NULL) {
                lv_obj_clear_flag(waiting, LV_OBJ_FLAG_HIDDEN);
            }
            if (lv_layer_top() != NULL) {
                lv_obj_add_flag(lv_layer_top(), LV_OBJ_FLAG_CLICKABLE);
            }
            waitingSince = lv_tick_get();
            timer = lv_timer_create(WaitingTimeout, 20000, NULL);
            lv_timer_set_repeat_count(timer, 1);
        }
    } else {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:653", "end wait anim: %d", isWaiting);
        if (!isWaiting) {
            return;
        }
        if (waiting != NULL) {
            lv_obj_add_flag(waiting, LV_OBJ_FLAG_HIDDEN);
        }
        if (lv_layer_top() != NULL) {
            lv_obj_clear_flag(lv_layer_top(), LV_OBJ_FLAG_CLICKABLE);
        }
        SetWaitingPos(0, 0);
        if (waitingGif != NULL) {
            PauseGif(waitingGif);
        }
        isWaiting = false;
    }
}

void SetWaitingPos(short x, short y)
{
    if (waitingGif != NULL) {
        lv_obj_set_x(waitingGif, x);
        lv_obj_set_y(waitingGif, y);
    }
}

void FitLabel(lv_obj_t *label, const lv_font_t *font, int letterSpace, int lineSpace, int maxWidth, unsigned char flags)
{
    lv_point_t w;
    lv_txt_get_size(&w, lv_label_get_text(label), font, letterSpace, lineSpace, maxWidth, flags);
    lv_obj_set_width(label, w.x);
    lv_obj_set_height(label, w.y);
}

void FitButton(lv_obj_t *button, lv_obj_t *label, int padX, int padY, int minWidth, int minHeight)
{
    lv_obj_update_layout(label);
    lv_coord_t width = lv_obj_get_width(label);
    lv_coord_t height = lv_obj_get_height(label);
    if (width > minWidth) {
        width += padX * 2;
    } else {
        width = minWidth;
    }
    if (height > minHeight) {
        height += padY * 2;
    } else {
        height = minHeight;
    }
    lv_obj_set_width(button, width);
    lv_obj_set_height(button, height);
}

static void CreateFaultReported(void)
{
    faultReported = lv_obj_create(lv_layer_top());
    lv_obj_set_width(faultReported, 800);
    lv_obj_set_height(faultReported, 480);
    lv_obj_set_x(faultReported, 0);
    lv_obj_set_y(faultReported, 0);
    lv_obj_set_style_radius(faultReported, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(faultReported, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(faultReported, 200, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(faultReported, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(faultReported, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    reportedPanel = lv_obj_create(faultReported);
    lv_obj_set_width(reportedPanel, 456);
    lv_obj_set_height(reportedPanel, 460);
    lv_obj_set_align(reportedPanel, LV_ALIGN_CENTER);
    lv_obj_clear_flag(reportedPanel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(reportedPanel, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(reportedPanel, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(reportedPanel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(reportedPanel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(reportedPanel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_flex_flow(reportedPanel, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(reportedPanel, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(reportedPanel, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    reportedTitle = lv_label_create(reportedPanel);
    lv_obj_set_width(reportedTitle, LV_SIZE_CONTENT);
    lv_obj_set_height(reportedTitle, LV_SIZE_CONTENT);
    lv_obj_set_x(reportedTitle, 0);
    lv_obj_set_y(reportedTitle, 22);
    lv_obj_set_align(reportedTitle, LV_ALIGN_TOP_MID);
    lv_label_set_text(reportedTitle, textFaultReportedSuccessfully[GetLanguage()]);
    lv_obj_set_style_text_color(reportedTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(reportedTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(reportedTitle, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(reportedTitle, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    reportedPhoto = lv_label_create(reportedPanel);
    lv_obj_set_width(reportedPhoto, LV_SIZE_CONTENT);
    lv_obj_set_height(reportedPhoto, LV_SIZE_CONTENT);
    lv_obj_set_x(reportedPhoto, 0);
    lv_obj_set_y(reportedPhoto, 62);
    lv_obj_set_align(reportedPhoto, LV_ALIGN_TOP_MID);
    lv_label_set_text(reportedPhoto, "请拍照留存");
    lv_obj_set_style_text_color(reportedPhoto, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(reportedPhoto, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(reportedPhoto, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(reportedPhoto, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    reportedOrder = lv_label_create(reportedPanel);
    lv_obj_set_width(reportedOrder, 440);
    lv_obj_set_height(reportedOrder, LV_SIZE_CONTENT);
    lv_label_set_text(reportedOrder, "SN:");
    lv_obj_set_style_text_color(reportedOrder, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(reportedOrder, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(reportedOrder, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(reportedOrder, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    reportedTime = lv_label_create(reportedPanel);
    lv_obj_set_width(reportedTime, LV_SIZE_CONTENT);
    lv_obj_set_height(reportedTime, LV_SIZE_CONTENT);
    lv_label_set_text(reportedTime, "上传时间:");
    lv_obj_set_style_text_color(reportedTime, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(reportedTime, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(reportedTime, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(reportedTime, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    reportedMail = lv_label_create(reportedPanel);
    lv_obj_set_width(reportedMail, LV_SIZE_CONTENT);
    lv_obj_set_height(reportedMail, LV_SIZE_CONTENT);
    lv_label_set_text(reportedMail, "客服邮箱:cs@creality.com");
    lv_obj_set_style_text_color(reportedMail, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(reportedMail, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(reportedMail, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(reportedMail, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    reportedQrcode = lv_qrcode_create(reportedPanel, 124, lv_color_hex(0xFFFFFF), lv_color_hex(0x29292C));
    lv_obj_set_width(reportedQrcode, 124);
    lv_obj_set_height(reportedQrcode, 124);
    reportedScan = lv_label_create(reportedPanel);
    lv_obj_set_width(reportedScan, LV_SIZE_CONTENT);
    lv_obj_set_height(reportedScan, LV_SIZE_CONTENT);
    lv_label_set_text(reportedScan, textPleaseScanWithTheCrealityCloud[GetLanguage()]);
    lv_obj_set_style_text_color(reportedScan, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(reportedScan, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(reportedScan, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(reportedScan, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    reportedOK = lv_btn_create(reportedPanel);
    lv_obj_set_width(reportedOK, 146);
    lv_obj_set_height(reportedOK, 60);
    lv_obj_add_flag(reportedOK, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(reportedOK, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(reportedOK, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(reportedOK, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(reportedOK, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(reportedOK, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(reportedOK, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelReportedOK = lv_label_create(reportedOK);
    lv_obj_set_width(labelReportedOK, LV_SIZE_CONTENT);
    lv_obj_set_height(labelReportedOK, LV_SIZE_CONTENT);
    lv_obj_set_align(labelReportedOK, LV_ALIGN_CENTER);
    lv_label_set_text(labelReportedOK, textOK_2[GetLanguage()]);
    lv_obj_set_style_text_color(labelReportedOK, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelReportedOK, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelReportedOK, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(reportedOK, ui_event_reportedOK, LV_EVENT_ALL, NULL);
    lv_obj_add_flag(faultReported, LV_OBJ_FLAG_HIDDEN);
}

void ShowFaultReported(const char *title, const char *order, const char *uploadTime, const char *qrcode)
{
    if (faultReported == NULL) {
        CreateFaultReported();
    }
    if (IsScreenOff()) {
        CloseScreenOff();
    }
    unsigned char language = GetLanguage();
    lv_label_set_text(reportedTitle, title);
    lv_label_set_text(reportedPhoto, textPleaseTakeAPhotoOfThis[language]);
    lv_label_set_text(reportedOrder, order);
    lv_label_set_text(reportedMail, textCustomerServiceCsCrealityCom[language]);
    lv_label_set_text(reportedScan, textPleaseScanWithTheCrealityCloud[language]);
    lv_label_set_text(reportedTime, uploadTime);
    lv_label_set_text(labelReportedOK, textOK_2[language]);
    lv_qrcode_update(reportedQrcode, qrcode, strlen(qrcode));
    lv_obj_clear_flag(faultReported, LV_OBJ_FLAG_HIDDEN);
    HideSideBar();
}

int CloseFaultReported(void)
{
    lv_obj_add_flag(faultReported, LV_OBJ_FLAG_HIDDEN);
}

static void ui_event_reportedOK(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    void *userData = lv_event_get_user_data(e);
    (void)userData;
    lv_obj_t *target = lv_event_get_target(e);
    (void)target;
    if (code == LV_EVENT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:884", "change screen");
        if (isFirstStart) {
            ChangePage(PAGE_SELFTEST_TIPS);
        }
        lv_obj_add_flag(faultReported, LV_OBJ_FLAG_HIDDEN);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:890", "----- ui_event_Msgbox2Btn1");
        ShowSideBar();
    }
}

void ShowUploadLogState(int state, int percent, const char *serial)
{
    (void)serial;
    if (!startSelftestUpload) {
        return;
    }
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:898", "refresh the upload log ,state is %d.", percent);
    switch (state) {
    case 0:
        ShowLogCompressed(100);
        if (percent > 0) {
            char text[256] = {0};
            snprintf(text, sizeof(text), "%s : %d%%", textUploading[GetLanguage()], percent);
            ShowMsgbox(text, NULL, 0, lv_scr_act());
        } else {
            ShowMsgbox(textUploading[GetLanguage()], NULL, 0, lv_scr_act());
        }
        break;
    case 1: {
        startSelftestUpload = false;
        ShowMsgbox(textUploadSuccessful[GetLanguage()], NULL, 1000, lv_scr_act());
        char order[100] = {0};
        const char *number = NULL;
        struct json_object *root = json_object_from_file(FileManagerGetMachineProductionInfoPath());
        if (root == NULL) {
            logcImpl(2, "k1_horizontal_ui/ui_Screen_Widgets.c:925", "no production info\n");
        }
        struct json_object *productionSn = json_object_object_get(root, "productionSn");
        if (productionSn != NULL && json_object_is_type(productionSn, json_type_string)) {
            number = json_object_get_string(productionSn);
        }
        json_object_put(root);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:935", "production sn = %s\n", number);
        SystemConfig config = GetSystemConfig();
        if (number == NULL) {
            snprintf(order, sizeof(order), "%s%s", "DN:", config.dn);
        } else {
            snprintf(order, sizeof(order), "%s%s", textWorkOrderNo[GetLanguage()], number);
        }
        struct timeval now;
        gettimeofday(&now, NULL);
        struct tm *tm = localtime(&now.tv_sec);
        char time[256] = {0};
        snprintf(time, sizeof(time), "%s%d/%d/%02d %02d:%02d", textUploadingTime[GetLanguage()], tm->tm_year + 1900,
                 tm->tm_mon + 1, tm->tm_mday, tm->tm_hour, tm->tm_min);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:951", "TimePath = %s", time);
        char url[256] = {0};
        if (uiStart.serverOption == 1) {
            snprintf(url, sizeof(url), "%s", "https://www.crealitycloud.cn/flowprint/tickets/choose-ticket");
        } else {
            snprintf(url, sizeof(url), "%s", "https://www.crealitycloud.com/flowprint/tickets/choose-ticket");
        }
        ShowFaultReported(textUploadSuccessful[GetLanguage()], order, time, url);
        break;
    }
    case 2:
        startSelftestUpload = false;
        ShowMsgbox(textUploadFailed_2[GetLanguage()], NULL, 2000, lv_scr_act());
        break;
    }
}

void ShowWifiConnect(lv_obj_t *screen, const char *ssid, bool known)
{
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:973", "load the network connect page");
    lv_obj_set_parent(ui_Screen_SettingsWifiPanel, screen);
    lv_textarea_set_text(ui_Screen_SettingsSsid, ssid);
    if (known) {
        lv_obj_add_flag(ui_Screen_SettingsSsid, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_state(ui_Screen_SettingsSsid, LV_STATE_FOCUSED);
        lv_obj_clear_state(ui_Screen_SettingsPassword, LV_STATE_FOCUSED);
        lv_keyboard_set_textarea(ui_Screen_SettingsKeyboard, ui_Screen_SettingsSsid);
    } else {
        lv_obj_clear_flag(ui_Screen_SettingsSsid, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_clear_state(ui_Screen_SettingsSsid, LV_STATE_FOCUSED);
        lv_obj_add_state(ui_Screen_SettingsPassword, LV_STATE_FOCUSED);
        lv_keyboard_set_textarea(ui_Screen_SettingsKeyboard, ui_Screen_SettingsPassword);
    }
    lv_textarea_set_text(ui_Screen_SettingsPassword, "");
    SettingsShowKeyboard();
}

static bool JoinReasons(char *text, int size, char chosen)
{
    if (text == NULL || size <= 0) {
        return false;
    }
    bool any = false;
    (void)any;
    int length = 0;
    for (int i = 0; i <= 3; i++) {
        if ((chosen >> i & 1) != 0) {
            any = true;
            switch (i) {
            case 0:
                snprintf(&text[length], size - length, "%s;", textFirstLayerIssue[1]);
                break;
            case 1:
                snprintf(&text[length], size - length, "%s;", textPoorDetail[1]);
                break;
            case 2:
                snprintf(&text[length], size - length, "%s;", textFailedPrint[1]);
                break;
            case 3:
                snprintf(&text[length], size - length, "%s;", textPoorPrintQuality[1]);
                break;
            default:
                break;
            }
            length = strlen(text);
        }
    }
    return true;
}

static void AfterAppraisal(void)
{
    do {
        if (IsCalibrationDue() || IsPartDue()) {
            AskMaintenance();
            break;
        }
        if (checkUpdateFlag != 0) {
            checkVersionFlag++;
            if (checkVersionFlag <= 0) {
                checkVersionFlag = 1;
            }
            EnterUpdatePage(1);
            if (CountCfsBoxes() != 0) {
                checkCfsVersionFlag++;
                if (checkCfsVersionFlag <= 0) {
                    checkCfsVersionFlag = 1;
                }
                EnterUpdatePage(5);
            }
        }
    } while (0);
}

static void ui_event_appraisalClose(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    (void)target;
    lv_obj_t *userData = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        appraisedPrint = 0;
        if (userData != NULL) {
            lv_obj_add_flag(userData, LV_OBJ_FLAG_HIDDEN);
            AfterAppraisal();
        }
    }
}

static void ui_event_reason(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    (void)target;
    lv_obj_t *userData = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        if (userData != NULL) {
            if (lv_obj_has_state(userData, LV_STATE_CHECKED)) {
                lv_obj_clear_state(userData, LV_STATE_CHECKED);
            } else {
                lv_obj_add_state(userData, LV_STATE_CHECKED);
            }
        }
    }
}

static lv_obj_t *CreateReason(lv_obj_t *parent, lv_coord_t width, lv_coord_t height, const lv_font_t *font,
                              const char *text)
{
    if (parent == NULL || font == NULL || text == NULL || width <= 40) {
        return NULL;
    }
    lv_obj_t *panel = lv_obj_create(parent);
    if (panel == NULL) {
        return NULL;
    }
    lv_obj_set_width(panel, width);
    lv_obj_set_height(panel, height);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panel, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *checkbox = lv_checkbox_create(panel);
    if (checkbox == NULL) {
        lv_obj_del(panel);
        return NULL;
    }
    lv_checkbox_set_text(checkbox, text);
    lv_obj_set_width(checkbox, 34);
    lv_obj_set_height(checkbox, 34);
    lv_obj_align(checkbox, LV_ALIGN_LEFT_MID, 1, 0);
    lv_obj_add_flag(checkbox, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_text_color(checkbox, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(checkbox, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(checkbox, font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(checkbox, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(checkbox, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_color(checkbox, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_opa(checkbox, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_width(checkbox, 2, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_color(checkbox, lv_color_hex(0xFFFFFF), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(checkbox, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(checkbox, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(checkbox, lv_color_hex(0x2D2E31), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(checkbox, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(checkbox, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_ext_click_area(checkbox, 10);
    lv_obj_t *name = lv_label_create(panel);
    if (name == NULL) {
        lv_obj_del(panel);
        return NULL;
    }
    lv_obj_set_width(name, width - 40);
    lv_obj_set_height(name, LV_SIZE_CONTENT);
    lv_obj_add_flag(name, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_align(name, LV_ALIGN_LEFT_MID, 40, 0);
    lv_label_set_text(name, text);
    lv_obj_set_style_text_color(name, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(name, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(name, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(name, font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(panel, ui_event_reason, LV_EVENT_CLICKED, checkbox);
    return panel;
}

static void SetReasonText(lv_obj_t *reason, const lv_font_t *font, const char *text)
{
    if (reason == NULL) {
        return;
    }
    if (lv_obj_get_child_cnt(reason) <= 1) {
        return;
    }
    lv_obj_t *checkbox = lv_obj_get_child(reason, 0);
    lv_obj_t *name = lv_obj_get_child(reason, 1);
    if (checkbox == NULL || name == NULL) {
        return;
    }
    lv_label_set_text(name, text);
    lv_obj_set_style_text_font(name, font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(checkbox, font, LV_PART_MAIN | LV_STATE_DEFAULT);
}

static void UncheckReason(lv_obj_t *reason)
{
    if (reason == NULL) {
        return;
    }
    if (lv_obj_get_child_cnt(reason) == 0) {
        return;
    }
    lv_obj_t *checkbox = lv_obj_get_child(reason, 0);
    if (checkbox == NULL) {
        return;
    }
    lv_obj_clear_state(checkbox, LV_STATE_CHECKED);
}

static bool IsReasonChecked(lv_obj_t *reason)
{
    if (reason == NULL) {
        return false;
    }
    if (lv_obj_get_child_cnt(reason) == 0) {
        return false;
    }
    lv_obj_t *checkbox = lv_obj_get_child(reason, 0);
    if (checkbox == NULL) {
        return false;
    }
    return lv_obj_has_state(checkbox, LV_STATE_CHECKED);
}

static void ui_event_submit(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    (void)target;
    lv_obj_t *userData = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        char answer = 0;
        char chosen = 0;
        if (buttonYes != NULL && lv_obj_has_state(buttonYes, LV_STATE_CHECKED)) {
            answer = 1;
        }
        if (buttonNo != NULL && lv_obj_has_state(buttonNo, LV_STATE_CHECKED)) {
            answer = answer | 2;
            if (appraisalReasons != NULL) {
                int count = 4;
                for (int i = 0; i < count; i++) {
                    if (i > 6) {
                        break;
                    }
                    if (IsReasonChecked(reasons[i])) {
                        chosen = 1 << i | chosen;
                    }
                }
            }
        }
        if (userData != NULL) {
            lv_obj_add_flag(userData, LV_OBJ_FLAG_HIDDEN);
        }
        if (appraisedPrint != 0) {
            if (answer == 1) {
                TrackAppraisal(0, "", appraisedPrint);
                ShowMsgbox(textThanksForYourFeedback[GetLanguage()], NULL, 1000, lv_scr_act());
                SetMsgboxClosed(AfterAppraisal);
            } else if (answer == 2) {
                char text[512] = {0};
                if (JoinReasons(text, 512, chosen)) {
                    TrackAppraisal(2, text, appraisedPrint);
                    ShowMsgbox(textThanksForYourFeedback[GetLanguage()], NULL, 1000, lv_scr_act());
                    SetMsgboxClosed(AfterAppraisal);
                }
            }
        }
        appraisedPrint = 0;
    }
}

static void ui_event_yes(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    (void)target;
    lv_obj_t *userData = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        if (userData != NULL && lv_obj_has_state(userData, LV_STATE_DISABLED)) {
            lv_obj_clear_state(userData, LV_STATE_DISABLED);
            lv_obj_add_state(userData, LV_STATE_CHECKED);
        }
        if (buttonYes != NULL) {
            lv_obj_add_state(buttonYes, LV_STATE_CHECKED);
        }
        if (buttonNo != NULL) {
            lv_obj_clear_state(buttonNo, LV_STATE_CHECKED);
        }
        if (appraisalThanks != NULL) {
            lv_obj_clear_flag(appraisalThanks, LV_OBJ_FLAG_HIDDEN);
        }
        if (appraisalReasons != NULL) {
            lv_obj_add_flag(appraisalReasons, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

static void ui_event_no(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    (void)target;
    lv_obj_t *userData = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        if (userData != NULL && lv_obj_has_state(userData, LV_STATE_DISABLED)) {
            lv_obj_clear_state(userData, LV_STATE_DISABLED);
            lv_obj_add_state(userData, LV_STATE_CHECKED);
        }
        if (buttonYes != NULL) {
            lv_obj_clear_state(buttonYes, LV_STATE_CHECKED);
        }
        if (buttonNo != NULL) {
            lv_obj_add_state(buttonNo, LV_STATE_CHECKED);
        }
        if (appraisalThanks != NULL) {
            lv_obj_add_flag(appraisalThanks, LV_OBJ_FLAG_HIDDEN);
        }
        if (appraisalReasons != NULL) {
            lv_obj_clear_flag(appraisalReasons, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

bool IsAppraisalMsgboxShown(void)
{
    if (appraisalMsgbox == NULL) {
        return false;
    }
    return lv_obj_is_visible(appraisalMsgbox);
}

void CreateAppraisalMsgbox(void)
{
    unsigned char language = GetLanguage();
    lv_font_t *font = lv_font24.font;
    if (language == 2 || language == 3 || language == 6) {
        font = lv_font22.font;
    }
    if (appraisalMsgbox == NULL) {
        lv_obj_t *back = lv_obj_create(lv_layer_top());
        if (back == NULL) {
            return;
        }
        lv_obj_set_width(back, 800);
        lv_obj_set_height(back, 480);
        lv_obj_set_x(back, 0);
        lv_obj_set_y(back, 0);
        lv_obj_set_style_radius(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(back, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(back, 200, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *panel = lv_obj_create(back);
        if (panel == NULL) {
            lv_obj_del(back);
            return;
        }
        lv_obj_set_width(panel, 630);
        lv_obj_set_height(panel, LV_SIZE_CONTENT);
        lv_obj_align(panel, LV_ALIGN_CENTER, 0, 0);
        lv_obj_set_style_radius(panel, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(panel, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_top(panel, 3, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_row(panel, 20, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_bottom(panel, 20, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_min_height(panel, 408, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *cross = lv_img_create(panel);
        if (cross == NULL) {
            lv_obj_del(back);
            return;
        }
        lv_obj_set_width(cross, LV_SIZE_CONTENT);
        lv_obj_set_height(cross, LV_SIZE_CONTENT);
        lv_obj_align(cross, LV_ALIGN_TOP_RIGHT, -15, 15);
        lv_img_set_src(cross, &ui_img_shared_23x23);
        lv_obj_add_flag(cross, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_ext_click_area(cross, 30);
        lv_obj_t *title = lv_label_create(panel);
        if (title == NULL) {
            lv_obj_del(back);
            return;
        }
        lv_obj_set_width(title, 600);
        lv_obj_set_height(title, LV_SIZE_CONTENT);
        lv_obj_align(title, LV_ALIGN_TOP_LEFT, 27, 45);
        lv_obj_set_style_text_color(title, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(title, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(title, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *answers = lv_obj_create(panel);
        if (answers == NULL) {
            lv_obj_del(back);
            return;
        }
        lv_obj_set_width(answers, 574);
        lv_obj_set_height(answers, 60);
        lv_obj_align_to(answers, title, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 20);
        lv_obj_clear_flag(answers, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(answers, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(answers, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(answers, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(answers, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(answers, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_flex_flow(answers, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(answers, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(answers, 34, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *yes = lv_btn_create(answers);
        if (yes == NULL) {
            lv_obj_del(back);
            return;
        }
        lv_obj_set_width(yes, 270);
        lv_obj_set_height(yes, 60);
        lv_obj_set_style_radius(yes, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(yes, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_CHECKED);
        lv_obj_set_style_bg_opa(yes, 255, LV_PART_MAIN | LV_STATE_CHECKED);
        lv_obj_set_style_border_width(yes, 0, LV_PART_MAIN | LV_STATE_CHECKED);
        lv_obj_set_style_shadow_width(yes, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(yes, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(yes, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(yes, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(yes, lv_color_hex(0x9398A1), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_opa(yes, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(yes, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *yesText = lv_label_create(yes);
        if (yesText == NULL) {
            lv_obj_del(back);
            return;
        }
        lv_obj_set_width(yesText, LV_SIZE_CONTENT);
        lv_obj_set_height(yesText, LV_SIZE_CONTENT);
        lv_obj_set_align(yesText, LV_ALIGN_CENTER);
        lv_obj_set_style_text_color(yesText, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(yesText, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(yesText, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(yesText, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *no = lv_btn_create(answers);
        if (no == NULL) {
            lv_obj_del(back);
            return;
        }
        lv_obj_set_width(no, 270);
        lv_obj_set_height(no, 60);
        lv_obj_set_style_radius(no, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(no, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_CHECKED);
        lv_obj_set_style_bg_opa(no, 255, LV_PART_MAIN | LV_STATE_CHECKED);
        lv_obj_set_style_border_width(no, 0, LV_PART_MAIN | LV_STATE_CHECKED);
        lv_obj_set_style_shadow_width(no, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(no, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(no, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(no, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(no, lv_color_hex(0x9398A1), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_opa(no, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(no, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *noText = lv_label_create(no);
        if (noText == NULL) {
            lv_obj_del(back);
            return;
        }
        lv_obj_set_width(noText, LV_SIZE_CONTENT);
        lv_obj_set_height(noText, LV_SIZE_CONTENT);
        lv_obj_set_align(noText, LV_ALIGN_CENTER);
        lv_obj_set_style_text_color(noText, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(noText, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(noText, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *thanks = lv_label_create(panel);
        if (thanks == NULL) {
            lv_obj_del(back);
            return;
        }
        lv_obj_set_width(thanks, 586);
        lv_obj_set_height(thanks, LV_SIZE_CONTENT);
        lv_obj_align_to(thanks, answers, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 30);
        lv_obj_set_style_text_color(thanks, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(thanks, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(thanks, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(thanks, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *why = lv_obj_create(panel);
        if (why == NULL) {
            lv_obj_del(back);
            return;
        }
        lv_obj_set_width(why, 596);
        lv_obj_set_height(why, LV_SIZE_CONTENT);
        lv_obj_clear_flag(why, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_align_to(why, answers, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 30);
        lv_obj_set_style_radius(why, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(why, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(why, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(why, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(why, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        int n = 0;
        lv_obj_t *firstLayer = CreateReason(why, 280, 60, font, textFirstLayerIssue[language]);
        if (firstLayer == NULL) {
            lv_obj_del(back);
            return;
        }
        lv_obj_align(firstLayer, LV_ALIGN_TOP_LEFT, 0, 0);
        lv_obj_t *poorDetail = CreateReason(why, 290, 60, font, textPoorDetail[language]);
        if (poorDetail == NULL) {
            lv_obj_del(back);
            return;
        }
        lv_obj_align_to(poorDetail, firstLayer, LV_ALIGN_OUT_RIGHT_MID, 10, 0);
        lv_obj_t *failedPrint = CreateReason(why, 280, 60, font, textFailedPrint[language]);
        if (failedPrint == NULL) {
            lv_obj_del(back);
            return;
        }
        lv_obj_align(failedPrint, LV_ALIGN_TOP_LEFT, 0, 60);
        lv_obj_t *poorQuality = CreateReason(why, 290, 60, font, textPoorPrintQuality[language]);
        if (poorQuality == NULL) {
            lv_obj_del(back);
            return;
        }
        lv_obj_align_to(poorQuality, failedPrint, LV_ALIGN_OUT_RIGHT_MID, 10, 0);
        lv_obj_t *submit = lv_btn_create(panel);
        if (submit == NULL) {
            lv_obj_del(back);
            return;
        }
        lv_obj_set_width(submit, 146);
        lv_obj_set_height(submit, 60);
        lv_obj_align(submit, LV_ALIGN_BOTTOM_MID, 0, -5);
        lv_obj_set_style_radius(submit, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(submit, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(submit, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(submit, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(submit, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(submit, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(submit, 100, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(submit, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_CHECKED);
        lv_obj_set_style_bg_opa(submit, 255, LV_PART_MAIN | LV_STATE_CHECKED);
        lv_obj_t *submitText = lv_label_create(submit);
        if (submitText == NULL) {
            lv_obj_del(back);
            return;
        }
        lv_obj_set_width(submitText, LV_SIZE_CONTENT);
        lv_obj_set_height(submitText, LV_SIZE_CONTENT);
        lv_obj_set_align(submitText, LV_ALIGN_CENTER);
        lv_obj_set_style_text_color(submitText, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(submitText, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(submitText, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        appraisalMsgbox = back;
        appraisalTitle = title;
        buttonYes = yes;
        labelYes = yesText;
        buttonNo = no;
        labelNo = noText;
        appraisalThanks = thanks;
        appraisalReasons = why;
        reasons[n++] = firstLayer;
        reasons[n++] = poorDetail;
        reasons[n++] = failedPrint;
        reasons[n++] = poorQuality;
        buttonSubmit = submit;
        labelSubmit = submitText;
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:1632", "create the print AppraisalMsgBoxBg , %p", back);
        lv_obj_add_event_cb(buttonYes, ui_event_yes, LV_EVENT_CLICKED, buttonSubmit);
        lv_obj_add_event_cb(buttonNo, ui_event_no, LV_EVENT_CLICKED, buttonSubmit);
        lv_obj_add_event_cb(buttonSubmit, ui_event_submit, LV_EVENT_CLICKED, back);
        lv_obj_add_event_cb(cross, ui_event_appraisalClose, LV_EVENT_CLICKED, back);
        lv_obj_add_flag(appraisalMsgbox, LV_OBJ_FLAG_HIDDEN);
    }
}

static void ShowAppraisal(int startTime)
{
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:1644", "start create_print_appraisal_msg");
    if (lv_layer_top() == NULL || appraisalMsgbox == NULL) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:1648", "start create_print_appraisal_msg");
        return;
    }
    appraisedPrint = startTime;
    unsigned char language = GetLanguage();
    lv_font_t *font = lv_font24.font;
    if (language == 2 || language == 3 || language == 6) {
        font = lv_font22.font;
    }
    lv_obj_clear_flag(appraisalMsgbox, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_state(buttonYes, LV_STATE_CHECKED);
    lv_obj_clear_state(buttonNo, LV_STATE_CHECKED);
    lv_obj_add_state(buttonSubmit, LV_STATE_DISABLED);
    lv_label_set_text(labelSubmit, textSubmit[language]);
    lv_label_set_text(appraisalThanks, textWeAreGladYouAreSatisfied[language]);
    lv_obj_add_flag(appraisalThanks, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(appraisalReasons, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(labelNo, textNo[language]);
    lv_label_set_text(labelYes, textYes[language]);
    lv_label_set_text(appraisalTitle, textAreYouSatisfiedWithThePrinted[language]);
    SetReasonText(reasons[0], font, textFirstLayerIssue[language]);
    SetReasonText(reasons[1], font, textPoorDetail[language]);
    SetReasonText(reasons[2], font, textFailedPrint[language]);
    SetReasonText(reasons[3], font, textPoorPrintQuality[language]);
    UncheckReason(reasons[0]);
    UncheckReason(reasons[1]);
    UncheckReason(reasons[2]);
    UncheckReason(reasons[3]);
    HideSideBar();
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:1681", "end create_print_appraisal_msg");
    return;
}

static void LeavePrintCompleted(void)
{
    PrintHomeClearCompleted();
    PrintHomeCloseCompleted();
    SetPrinterItem(UI_SET_PRINT_CONTROL, 1, "1");
}

static void ui_event_labelRateUs(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    (void)target;
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        LeavePrintCompleted();
        ShowAppraisal(GetPrintRecord().startTime);
    }
}

static void ui_event_completedOK(lv_event_t *e)
{
    (void)e;
    PlayTouchTone(1);
    LeavePrintCompleted();
}

static void ui_event_buttonPrintAgain(lv_event_t *e)
{
    (void)e;
    PlayTouchTone(1);
    LeavePrintCompleted();
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:1720", "-----print_complete click restart");
    char text[12] = {0};
    int count = 1;
    snprintf(text, sizeof(text), "22\t%d", count);
    GetPrinterItem(UI_GET_DEV_GCODE_FILE_PATH, strlen(text), text);
}

void CreatePrintCompletedMsg(void)
{
    char path[256] = {0};
    if (completedMsgbox == NULL) {
        if (lv_layer_top() == NULL) {
            return;
        }
        lv_obj_t *back = lv_obj_create(lv_layer_top());
        if (back == NULL) {
            return;
        }
        lv_obj_set_width(back, 800);
        lv_obj_set_height(back, 480);
        lv_obj_set_x(back, 0);
        lv_obj_set_y(back, 0);
        lv_obj_set_style_radius(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(back, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(back, 200, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *panel = lv_obj_create(back);
        if (panel == NULL) {
            lv_obj_del(back);
            return;
        }
        lv_obj_set_width(panel, 418);
        lv_obj_set_height(panel, LV_SIZE_CONTENT);
        lv_obj_align(panel, LV_ALIGN_CENTER, 0, 0);
        lv_obj_set_style_radius(panel, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(panel, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_flex_flow(panel, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(panel, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(panel, 15, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_top(panel, 21, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_bottom(panel, 20, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *pictureBox = lv_obj_create(panel);
        if (pictureBox == NULL) {
            lv_obj_del(back);
            return;
        }
        lv_obj_set_width(pictureBox, 96);
        lv_obj_set_height(pictureBox, 96);
        lv_obj_set_style_radius(pictureBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(pictureBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(pictureBox, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_clear_flag(pictureBox, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_border_width(pictureBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        completedPicture = lv_img_create(pictureBox);
        if (completedPicture == NULL) {
            lv_obj_del(back);
            return;
        }
        lv_obj_set_width(completedPicture, LV_SIZE_CONTENT);
        lv_obj_set_height(completedPicture, LV_SIZE_CONTENT);
        lv_obj_align(completedPicture, LV_ALIGN_CENTER, 0, 0);
        snprintf(path, sizeof(path), "S:%s", FileManagerGetDefaultFileIconPath());
        lv_img_set_src(completedPicture, path);
        lv_obj_t *titleBox = lv_obj_create(panel);
        if (titleBox == NULL) {
            lv_obj_del(back);
            return;
        }
        lv_obj_set_width(titleBox, 418);
        lv_obj_set_height(titleBox, 30);
        lv_obj_set_style_radius(titleBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(titleBox, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(titleBox, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(titleBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_flex_flow(titleBox, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(titleBox, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(titleBox, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(titleBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        completedTitle = lv_label_create(titleBox);
        if (completedTitle == NULL) {
            lv_obj_del(back);
            return;
        }
        lv_obj_set_width(completedTitle, LV_SIZE_CONTENT);
        lv_obj_set_height(completedTitle, LV_SIZE_CONTENT);
        lv_label_set_text(completedTitle, "");
        lv_obj_set_style_text_color(completedTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(completedTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(completedTitle, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(completedTitle, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *usage = lv_obj_create(panel);
        if (usage == NULL) {
            lv_obj_del(back);
            return;
        }
        lv_obj_set_width(usage, 418);
        lv_obj_set_height(usage, 30);
        lv_obj_clear_flag(usage, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(usage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(usage, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(usage, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(usage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(usage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *clockIcon = lv_img_create(usage);
        if (clockIcon == NULL) {
            lv_obj_del(back);
            return;
        }
        lv_obj_set_width(clockIcon, LV_SIZE_CONTENT);
        lv_obj_set_height(clockIcon, LV_SIZE_CONTENT);
        lv_obj_align(clockIcon, LV_ALIGN_TOP_LEFT, 77, 0);
        memset(path, 0, sizeof(path));
        snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "time_used_1.png");
        lv_img_set_src(clockIcon, path);
        completedTime = lv_label_create(usage);
        if (completedTime == NULL) {
            lv_obj_del(back);
            return;
        }
        lv_obj_set_width(completedTime, LV_SIZE_CONTENT);
        lv_obj_set_height(completedTime, LV_SIZE_CONTENT);
        lv_obj_align_to(completedTime, clockIcon, LV_ALIGN_OUT_RIGHT_TOP, 6, -3);
        lv_label_set_text(completedTime, "");
        lv_obj_set_style_text_color(completedTime, lv_color_hex(0x9398A1), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(completedTime, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(completedTime, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(completedTime, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *spoolIcon = lv_img_create(usage);
        if (spoolIcon == NULL) {
            lv_obj_del(back);
            return;
        }
        lv_obj_set_width(spoolIcon, LV_SIZE_CONTENT);
        lv_obj_set_height(spoolIcon, LV_SIZE_CONTENT);
        lv_obj_align(spoolIcon, LV_ALIGN_TOP_LEFT, 226, 0);
        memset(path, 0, sizeof(path));
        snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "fila_used_1.png");
        lv_img_set_src(spoolIcon, path);
        completedUsed = lv_label_create(usage);
        if (completedUsed == NULL) {
            lv_obj_del(back);
            return;
        }
        lv_obj_set_width(completedUsed, LV_SIZE_CONTENT);
        lv_obj_set_height(completedUsed, LV_SIZE_CONTENT);
        lv_obj_align_to(completedUsed, spoolIcon, LV_ALIGN_OUT_RIGHT_TOP, 6, -3);
        lv_label_set_text(completedUsed, "");
        lv_obj_set_style_text_color(completedUsed, lv_color_hex(0x9398A1), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(completedUsed, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(completedUsed, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(completedUsed, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *buttons = lv_obj_create(panel);
        if (buttons == NULL) {
            lv_obj_del(back);
            return;
        }
        lv_obj_set_width(buttons, 418);
        lv_obj_set_height(buttons, 60);
        lv_obj_clear_flag(buttons, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(buttons, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(buttons, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(buttons, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(buttons, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(buttons, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_flex_flow(buttons, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(buttons, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(buttons, 52, LV_PART_MAIN | LV_STATE_DEFAULT);
        buttonPrintAgain = lv_btn_create(buttons);
        if (buttonPrintAgain == NULL) {
            lv_obj_del(back);
            return;
        }
        lv_obj_set_width(buttonPrintAgain, 146);
        lv_obj_set_height(buttonPrintAgain, 60);
        lv_obj_set_style_radius(buttonPrintAgain, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(buttonPrintAgain, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(buttonPrintAgain, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(buttonPrintAgain, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(buttonPrintAgain, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        labelPrintAgain = lv_label_create(buttonPrintAgain);
        if (labelPrintAgain == NULL) {
            lv_obj_del(back);
            return;
        }
        lv_obj_set_width(labelPrintAgain, 136);
        lv_obj_set_height(labelPrintAgain, LV_SIZE_CONTENT);
        lv_obj_set_align(labelPrintAgain, LV_ALIGN_CENTER);
        lv_obj_set_style_text_color(labelPrintAgain, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(labelPrintAgain, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(labelPrintAgain, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(labelPrintAgain, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        completedOK = lv_btn_create(buttons);
        if (completedOK == NULL) {
            lv_obj_del(back);
            return;
        }
        lv_obj_set_width(completedOK, 146);
        lv_obj_set_height(completedOK, 60);
        lv_obj_set_style_radius(completedOK, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(completedOK, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(completedOK, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(completedOK, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(completedOK, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        labelCompletedOK = lv_label_create(completedOK);
        if (labelCompletedOK == NULL) {
            lv_obj_del(back);
            return;
        }
        lv_obj_set_width(labelCompletedOK, LV_SIZE_CONTENT);
        lv_obj_set_height(labelCompletedOK, LV_SIZE_CONTENT);
        lv_obj_set_align(labelCompletedOK, LV_ALIGN_CENTER);
        lv_label_set_text(labelCompletedOK, textOK_2[GetLanguage()]);
        lv_obj_set_style_text_color(labelCompletedOK, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(labelCompletedOK, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(labelCompletedOK, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        labelRateUs = lv_label_create(panel);
        if (labelRateUs == NULL) {
            lv_obj_del(back);
            return;
        }
        lv_obj_set_width(labelRateUs, LV_SIZE_CONTENT);
        lv_obj_set_height(labelRateUs, 35);
        lv_obj_set_style_text_color(labelRateUs, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(labelRateUs, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(labelRateUs, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(labelRateUs, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_opa(labelRateUs, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(labelRateUs, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_side(labelRateUs, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_add_flag(labelRateUs, LV_OBJ_FLAG_CLICKABLE);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:2019", "create the printcompleted msg, %p", back);
        completedMsgbox = back;
        lv_obj_add_flag(completedMsgbox, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_event_cb(labelRateUs, ui_event_labelRateUs, LV_EVENT_CLICKED, completedMsgbox);
        lv_obj_add_event_cb(buttonPrintAgain, ui_event_buttonPrintAgain, LV_EVENT_CLICKED, completedMsgbox);
        lv_obj_add_event_cb(completedOK, ui_event_completedOK, LV_EVENT_CLICKED, completedMsgbox);
    }
}

void ShowPrintCompletedMsg(int what, const char *time, const char *used, const void *picture, int fault,
                           void (*left)(lv_event_t *), void (*right)(lv_event_t *))
{
    (void)fault;
    (void)left;
    (void)right;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:2034", "start create_printcompleted_msg");
    char path[256];
    switch ((int)completedMsgbox) {
    case 0:
        logcImpl(2, "k1_horizontal_ui/ui_Screen_Widgets.c:2037", "printcompleted_msg is empty");
        return;
    default: {
        if (IsScreenOff()) {
            CloseScreenOff();
        }
        lv_label_set_text(completedTime, time);
        lv_label_set_text(completedUsed, used);
        lv_label_set_text(labelRateUs, textRateUs[GetLanguage()]);
        lv_label_set_text(labelCompletedOK, textOK_2[GetLanguage()]);
        lv_label_set_text(labelPrintAgain, textPrintAgain[GetLanguage()]);
        lv_obj_clear_flag(completedMsgbox, LV_OBJ_FLAG_HIDDEN);
        memset(path, 0, sizeof(path));
        int width = 0;
        int height = 0;
        switch (what) {
        case 1:
            snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "print_completed.png");
            lv_img_set_src(completedPicture, path);
            lv_obj_update_layout(completedPicture);
            lv_img_set_zoom(completedPicture, 256);
            lv_label_set_text(completedTitle, textPrintCompleted[GetLanguage()]);
            lv_obj_clear_flag(buttonPrintAgain, LV_OBJ_FLAG_HIDDEN);
            break;
        case 2:
            if (picture != NULL) {
                lv_img_set_src(completedPicture, picture);
            }
            lv_obj_update_layout(completedPicture);
            width = lv_obj_get_width(completedPicture);
            height = lv_obj_get_height(completedPicture);
            if (width > 0 && height > 0) {
                int larger = width > height ? width : height;
                int scale = 24576 / larger;
                logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:2087", "MsgboxImgPrint width: %d,height:%d, scale:%d",
                         width, height, scale);
                lv_img_set_zoom(completedPicture, scale);
            } else {
                logcImpl(2, "k1_horizontal_ui/ui_Screen_Widgets.c:2093", "MsgboxImgPrint width: %d,height:%d", width,
                         height);
            }
            lv_label_set_text(completedTitle, textPrintingHasBeenCanceled[GetLanguage()]);
            lv_obj_add_flag(buttonPrintAgain, LV_OBJ_FLAG_HIDDEN);
            break;
        case 3:
            if (picture != NULL) {
                lv_img_set_src(completedPicture, picture);
            }
            lv_obj_update_layout(completedPicture);
            width = lv_obj_get_width(completedPicture);
            height = lv_obj_get_height(completedPicture);
            if (width > 0 && height > 0) {
                int larger = width > height ? width : height;
                int scale = 24576 / larger;
                logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:2119", "MsgboxImgPrint width: %d,height:%d, scale:%d",
                         width, height, scale);
                lv_img_set_zoom(completedPicture, scale);
            } else {
                logcImpl(2, "k1_horizontal_ui/ui_Screen_Widgets.c:2125", "MsgboxImgPrint width: %d,height:%d", width,
                         height);
            }
            lv_label_set_text_fmt(completedTitle, "%s", textPrintingHasBeenCanceled[GetLanguage()]);
            lv_obj_add_flag(buttonPrintAgain, LV_OBJ_FLAG_HIDDEN);
            break;
        case 4:
            if (picture != NULL) {
                lv_img_set_src(completedPicture, picture);
            }
            lv_obj_update_layout(completedPicture);
            width = lv_obj_get_width(completedPicture);
            height = lv_obj_get_height(completedPicture);
            if (width > 0 && height > 0) {
                int larger = width > height ? width : height;
                int scale = 24576 / larger;
                logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:2150", "MsgboxImgPrint width: %d,height:%d, scale:%d",
                         width, height, scale);
                lv_img_set_zoom(completedPicture, scale);
            } else {
                logcImpl(2, "k1_horizontal_ui/ui_Screen_Widgets.c:2156", "MsgboxImgPrint width: %d,height:%d", width,
                         height);
            }
            lv_label_set_text_fmt(completedTitle, "%s", textPrintingHasBeenCanceled[GetLanguage()]);
            lv_obj_add_flag(buttonPrintAgain, LV_OBJ_FLAG_HIDDEN);
            break;
        default:
            snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "print_completed.png");
            lv_img_set_src(completedPicture, path);
            lv_obj_update_layout(completedPicture);
            lv_img_set_zoom(completedPicture, 256);
            lv_label_set_text(completedTitle, textPrintCompleted[GetLanguage()]);
            lv_obj_clear_flag(buttonPrintAgain, LV_OBJ_FLAG_HIDDEN);
            break;
        }
        HideSideBar();
        break;
    }
    }
}

void ClosePrintCompletedMsg(void)
{
    if (completedMsgbox != NULL) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:2195", "the completed msgbox, %p", completedMsgbox);
        lv_obj_add_flag(completedMsgbox, LV_OBJ_FLAG_HIDDEN);
    }
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:2198", "close_printcompleted_msg");
    ShowSideBar();
}

static void ui_event_privacyMsgbox(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    lv_obj_t *widgetsMsgbox = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        int count = lv_obj_get_child_cnt(widgetsMsgbox);
        lv_obj_t *panel = lv_obj_get_child(widgetsMsgbox, count - 1);
        if (target == lv_obj_get_child(panel, 1)) {
            lv_obj_del(widgetsMsgbox);
            EnterPrivacyPage();
        } else if (target == lv_obj_get_child(panel, 2)) {
            lv_obj_del(widgetsMsgbox);
        } else if (target == lv_obj_get_child(panel, 3)) {
            CmdSetAgreePrivacy(true);
            CmdSetDataCollect(true);
            lv_obj_del(widgetsMsgbox);
        }
    }
}

void ShowPrivacyMsgbox(const char *text, const char *left, const char *right, void (*leftPressed)(lv_event_t *),
                       void (*rightPressed)(lv_event_t *))
{
    if (IsScreenOff()) {
        CloseScreenOff();
    }
    unsigned char language = GetLanguage();
    lv_obj_t *back = lv_obj_create(lv_layer_top());
    lv_obj_set_width(back, 800);
    lv_obj_set_height(back, 480);
    lv_obj_clear_flag(back, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(back, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(back, 180, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *panel = lv_obj_create(back);
    lv_obj_set_width(panel, 418);
    lv_obj_set_height(panel, 300);
    lv_obj_set_x(panel, 191);
    lv_obj_set_y(panel, 79);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panel, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *title = lv_label_create(panel);
    lv_obj_set_width(title, LV_SIZE_CONTENT);
    lv_obj_set_height(title, LV_SIZE_CONTENT);
    lv_obj_set_x(title, 0);
    lv_obj_set_y(title, 20);
    lv_obj_set_align(title, LV_ALIGN_TOP_MID);
    lv_label_set_long_mode(title, LV_LABEL_LONG_SCROLL);
    lv_label_set_text(title, textTips[language]);
    lv_obj_set_style_text_color(title, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(title, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(title, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *message = lv_label_create(panel);
    lv_obj_set_width(message, 400);
    lv_obj_set_height(message, 172);
    lv_obj_align(message, LV_ALIGN_TOP_MID, 0, 90);
    lv_label_set_long_mode(message, LV_LABEL_LONG_DOT);
    lv_label_set_recolor(message, true);
    lv_label_set_text(message, text);
    lv_obj_add_flag(message, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_text_color(message, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(message, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(message, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(message, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *leftButton = lv_btn_create(panel);
    lv_obj_set_width(leftButton, 146);
    lv_obj_set_height(leftButton, 60);
    lv_obj_set_x(leftButton, 28);
    lv_obj_set_y(leftButton, 220);
    lv_obj_add_flag(leftButton, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(leftButton, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(leftButton, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(leftButton, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(leftButton, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(leftButton, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(leftButton, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *leftLabel = lv_label_create(leftButton);
    lv_obj_set_width(leftLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(leftLabel, LV_SIZE_CONTENT);
    lv_obj_set_align(leftLabel, LV_ALIGN_CENTER);
    lv_label_set_text(leftLabel, left);
    lv_obj_set_style_text_color(leftLabel, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(leftLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(leftLabel, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *rightButton = lv_btn_create(panel);
    lv_obj_set_width(rightButton, 146);
    lv_obj_set_height(rightButton, 60);
    lv_obj_set_x(rightButton, 244);
    lv_obj_set_y(rightButton, 220);
    lv_obj_add_flag(rightButton, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(rightButton, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(rightButton, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(rightButton, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rightButton, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(rightButton, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(rightButton, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *rightLabel = lv_label_create(rightButton);
    lv_obj_set_width(rightLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(rightLabel, LV_SIZE_CONTENT);
    lv_obj_set_align(rightLabel, LV_ALIGN_CENTER);
    lv_label_set_text(rightLabel, right);
    lv_obj_set_style_text_color(rightLabel, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(rightLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(rightLabel, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (leftPressed != NULL) {
        lv_obj_add_event_cb(leftButton, leftPressed, LV_EVENT_ALL, leftButton);
    }
    if (rightPressed != NULL) {
        lv_obj_add_event_cb(rightButton, rightPressed, LV_EVENT_ALL, leftButton);
    }
    lv_obj_add_event_cb(leftButton, ui_event_privacyMsgbox, LV_EVENT_ALL, back);
    lv_obj_add_event_cb(rightButton, ui_event_privacyMsgbox, LV_EVENT_ALL, back);
    lv_obj_add_event_cb(message, ui_event_privacyMsgbox, LV_EVENT_ALL, back);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:2340", "Privacypage msgbox create success");
}

void EnterPrivacyPage(void)
{
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:2345", "enter the Privacypage");
    pageBeforePrivacy = GetCurrentPage();
    ChangePage(PAGE_SELFTEST_PRIVACY_POLICY);
}

void PrivacyNothing(void)
{
}

static void CancelLevel(void)
{
    PlayTouchTone(1);
    CloseSelftestMsgbox();
}

static void GoToLevel(void)
{
    PlayTouchTone(1);
    CloseSelftestMsgbox();
    AxisMoveUncheckAll();
    AxisMoveCheckCutter();
    AxisMoveCheckInputShaping();
    AxisMoveSelectTab(4);
    ChangePage(PAGE_AXIS_MOVE);
}

void TipsUserGoToLevel(void)
{
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:2396", "tips user go to level");
    int language = GetLanguage();
    MsgboxAction actions[2] = {CancelLevel, GoToLevel};
    ShowSelftestMsgbox(textTips[language], textAfterTheUpgradePleaseRecalibrateBefore[language], textCancel_1[language],
                       textOK_2[language], actions);
}

void ShowNewPrivacyPolicy(void)
{
    hasNewPrivacyPolicy = true;
    ShowPrivacyUpdate();
}

unsigned char HasNewPrivacyPolicy(void)
{
    return hasNewPrivacyPolicy;
}

static void ClosePrivacyUpdate(void)
{
    if (privacyUpdate != NULL) {
        lv_obj_del(privacyUpdate);
    }
    privacyUpdate = NULL;
}

static void ui_event_privacyUpdate(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    void *button = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        if (button == NULL) {
            return;
        }
        if (atoi(button) == 1) {
            ClosePrivacyUpdate();
            BlockSideBarByDialog(false);
            EnterPrivacyPage();
        } else if (atoi(button) == 2) {
            CmdSetAgreePrivacy(false);
            CmdSetDataCollect(false);
            ClosePrivacyUpdate();
            BlockSideBarByDialog(false);
            hasNewPrivacyPolicy = false;
            SetPrinterItem(UI_SET_DEVICE_STATE_PUSH, 3, "61");
            if (GetConfig().selfTestSw == 0) {
                TipsUserGoToLevel();
            }
        } else if (atoi(button) == 3) {
            CmdSetAgreePrivacy(true);
            CmdSetDataCollect(true);
            ClosePrivacyUpdate();
            BlockSideBarByDialog(false);
            hasNewPrivacyPolicy = false;
            if (GetConfig().selfTestSw == 0) {
                TipsUserGoToLevel();
            }
        }
    }
}

void ShowPrivacyUpdate(void)
{
    if (IsScreenOff()) {
        CloseScreenOff();
    }
    unsigned char language = GetLanguage();
    privacyUpdate = lv_obj_create(lv_layer_top());
    lv_obj_set_width(privacyUpdate, 800);
    lv_obj_set_height(privacyUpdate, 480);
    lv_obj_clear_flag(privacyUpdate, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(privacyUpdate, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(privacyUpdate, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(privacyUpdate, 180, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(privacyUpdate, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(privacyUpdate, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *panel = lv_obj_create(privacyUpdate);
    lv_obj_set_width(panel, 418);
    lv_obj_set_height(panel, 300);
    lv_obj_set_align(panel, LV_ALIGN_CENTER);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panel, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *title = lv_label_create(panel);
    lv_obj_set_width(title, LV_SIZE_CONTENT);
    lv_obj_set_height(title, LV_SIZE_CONTENT);
    lv_obj_set_y(title, 20);
    lv_obj_set_align(title, LV_ALIGN_TOP_MID);
    lv_label_set_long_mode(title, LV_LABEL_LONG_SCROLL);
    lv_label_set_text(title, textTips[language]);
    lv_obj_set_style_text_color(title, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(title, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(title, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *message = lv_label_create(panel);
    lv_obj_set_width(message, 400);
    lv_obj_set_height(message, 172);
    lv_obj_align(message, LV_ALIGN_TOP_MID, 0, 90);
    lv_label_set_long_mode(message, LV_LABEL_LONG_DOT);
    lv_label_set_recolor(message, true);
    lv_label_set_text(message, textPrivacyPolicyUpdatedDoYouAgree[language]);
    lv_obj_add_flag(message, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_text_color(message, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(message, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(message, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(message, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(message, true);
    int buttonWidth = 146;
    if (language == 4) {
        buttonWidth = 160;
    }
    lv_obj_t *disagree = lv_btn_create(panel);
    lv_obj_set_width(disagree, buttonWidth);
    lv_obj_set_height(disagree, 60);
    lv_obj_align(disagree, LV_ALIGN_TOP_LEFT, 28, 220);
    lv_obj_add_flag(disagree, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(disagree, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(disagree, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(disagree, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(disagree, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(disagree, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(disagree, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *disagreeLabel = lv_label_create(disagree);
    lv_obj_set_width(disagreeLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(disagreeLabel, LV_SIZE_CONTENT);
    lv_obj_set_align(disagreeLabel, LV_ALIGN_CENTER);
    lv_label_set_text(disagreeLabel, textDisagree[language]);
    lv_obj_set_style_text_color(disagreeLabel, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(disagreeLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(disagreeLabel, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *agree = lv_btn_create(panel);
    lv_obj_set_width(agree, buttonWidth);
    lv_obj_set_height(agree, 60);
    lv_obj_align(agree, LV_ALIGN_TOP_RIGHT, -28, 220);
    lv_obj_add_flag(agree, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(agree, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(agree, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(agree, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(agree, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(agree, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(agree, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *agreeLabel = lv_label_create(agree);
    lv_obj_set_width(agreeLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(agreeLabel, LV_SIZE_CONTENT);
    lv_obj_set_align(agreeLabel, LV_ALIGN_CENTER);
    lv_label_set_text(agreeLabel, textAgree[language]);
    lv_obj_set_style_text_color(agreeLabel, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(agreeLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(agreeLabel, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(disagree, ui_event_privacyUpdate, LV_EVENT_ALL, "2");
    lv_obj_add_event_cb(agree, ui_event_privacyUpdate, LV_EVENT_ALL, "3");
    lv_obj_add_event_cb(message, ui_event_privacyUpdate, LV_EVENT_ALL, "1");
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:2574", "Privacy changed msgbox create success");
    BlockSideBarByDialog(true);
    HideSideBar();
}

void ShowSelftestMsgbox(const char *title, const char *text, const char *left, const char *right,
                        const MsgboxAction *actions)
{
    if (IsScreenOff()) {
        CloseScreenOff();
    }
    if (question == NULL) {
        unsigned char language = GetLanguage();
        question = lv_obj_create(lv_layer_top());
        lv_obj_set_width(question, 800);
        lv_obj_set_height(question, 480);
        lv_obj_clear_flag(question, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(question, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(question, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(question, 180, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(question, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(question, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        if (lv_layer_top() != NULL) {
            lv_obj_add_flag(lv_layer_top(), LV_OBJ_FLAG_CLICKABLE);
        }
        questionPanel = lv_obj_create(question);
        lv_obj_set_width(questionPanel, 470);
        lv_obj_set_height(questionPanel, 320);
        lv_obj_set_align(questionPanel, LV_ALIGN_CENTER);
        lv_obj_clear_flag(questionPanel, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(questionPanel, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(questionPanel, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(questionPanel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(questionPanel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(questionPanel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        questionTitle = lv_label_create(questionPanel);
        lv_obj_set_width(questionTitle, LV_SIZE_CONTENT);
        lv_obj_set_height(questionTitle, LV_SIZE_CONTENT);
        lv_obj_set_x(questionTitle, 0);
        lv_obj_set_y(questionTitle, 20);
        lv_obj_set_align(questionTitle, LV_ALIGN_TOP_MID);
        lv_label_set_long_mode(questionTitle, LV_LABEL_LONG_SCROLL);
        lv_label_set_text(questionTitle, textTips[language]);
        lv_obj_set_style_text_color(questionTitle, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(questionTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(questionTitle, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(questionTitle, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        questionText = lv_label_create(questionPanel);
        lv_obj_set_width(questionText, 362);
        lv_obj_set_height(questionText, LV_SIZE_CONTENT);
        lv_obj_align_to(questionText, questionTitle, LV_ALIGN_OUT_BOTTOM_MID, 0, 20);
        lv_label_set_long_mode(questionText, LV_LABEL_LONG_WRAP);
        lv_label_set_recolor(questionText, true);
        lv_label_set_text(questionText, "");
        lv_obj_set_style_text_color(questionText, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(questionText, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(questionText, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(questionText, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        questionLeft = lv_btn_create(questionPanel);
        lv_obj_set_width(questionLeft, 146);
        lv_obj_set_height(questionLeft, 60);
        lv_obj_set_x(questionLeft, 40);
        lv_obj_set_y(questionLeft, 240);
        lv_obj_set_align(questionLeft, LV_ALIGN_TOP_LEFT);
        lv_obj_add_flag(questionLeft, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(questionLeft, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(questionLeft, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(questionLeft, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(questionLeft, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(questionLeft, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(questionLeft, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        labelQuestionLeft = lv_label_create(questionLeft);
        lv_obj_set_width(labelQuestionLeft, LV_SIZE_CONTENT);
        lv_obj_set_height(labelQuestionLeft, LV_SIZE_CONTENT);
        lv_obj_set_align(labelQuestionLeft, LV_ALIGN_CENTER);
        lv_label_set_text(labelQuestionLeft, textCancel_1[language]);
        lv_obj_set_style_text_color(labelQuestionLeft, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(labelQuestionLeft, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(labelQuestionLeft, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        questionRight = lv_btn_create(questionPanel);
        lv_obj_set_width(questionRight, 146);
        lv_obj_set_height(questionRight, 60);
        lv_obj_set_x(questionRight, -40);
        lv_obj_set_y(questionRight, 240);
        lv_obj_set_align(questionRight, LV_ALIGN_TOP_RIGHT);
        lv_obj_add_flag(questionRight, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(questionRight, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(questionRight, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(questionRight, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(questionRight, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(questionRight, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(questionRight, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        labelQuestionRight = lv_label_create(questionRight);
        lv_obj_set_width(labelQuestionRight, LV_SIZE_CONTENT);
        lv_obj_set_height(labelQuestionRight, LV_SIZE_CONTENT);
        lv_obj_set_align(labelQuestionRight, LV_ALIGN_CENTER);
        lv_label_set_text(labelQuestionRight, "");
        lv_obj_set_style_text_color(labelQuestionRight, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(labelQuestionRight, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(labelQuestionRight, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_add_event_cb(questionLeft, ui_event_question, LV_EVENT_ALL, "1");
        lv_obj_add_event_cb(questionRight, ui_event_question, LV_EVENT_ALL, "2");
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:2690", "Lower msgbox priority1");
    } else if (lv_obj_has_flag(question, LV_OBJ_FLAG_HIDDEN)) {
        if (lv_layer_top() != NULL) {
            lv_obj_add_flag(lv_layer_top(), LV_OBJ_FLAG_CLICKABLE);
        }
        lv_obj_clear_flag(question, LV_OBJ_FLAG_HIDDEN);
    } else {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:2703", "msgbox exists,quit!");
        return;
    }
    if (questionTitle != NULL && title != NULL) {
        lv_label_set_text(questionTitle, title);
    }
    if (questionText != NULL && text != NULL) {
        lv_label_set_text(questionText, text);
    }
    if (questionText != NULL && questionTitle != NULL) {
        lv_obj_update_layout(questionText);
        lv_obj_update_layout(questionTitle);
        lv_coord_t height = lv_obj_get_height(questionText);
        lv_coord_t titleHeight = lv_obj_get_height(questionTitle);
        lv_coord_t top = lv_obj_get_y(questionTitle);
        int gap = (240 - height - top - titleHeight) / 2;
        gap = gap <= 26 ? (gap < 6 ? 6 : gap) : 26;
        if (top + height + titleHeight + gap > 240) {
            lv_obj_set_width(questionPanel, 500);
            lv_obj_set_width(questionText, 480);
        }
        lv_obj_align_to(questionText, questionTitle, LV_ALIGN_OUT_BOTTOM_MID, 0, gap);
        lv_obj_update_layout(questionText);
        lv_coord_t newHeight = lv_obj_get_height(questionText);
        lv_coord_t newTop = lv_obj_get_y(questionText);
        if (newTop + newHeight <= 199) {
            lv_obj_set_style_text_line_space(questionText, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
        }
    }
    if (right == NULL || left == NULL) {
        if (right == NULL && left == NULL) {
            lv_obj_add_flag(questionLeft, LV_OBJ_FLAG_HIDDEN);
            lv_obj_align(questionRight, LV_ALIGN_TOP_MID, 0, 240);
            questionActions[1] = CloseSelftestMsgbox;
            lv_label_set_text(labelQuestionRight, textOK_2[GetLanguage()]);
            return;
        }
        if (left != NULL) {
            lv_obj_add_flag(questionRight, LV_OBJ_FLAG_HIDDEN);
            lv_obj_align(questionLeft, LV_ALIGN_TOP_MID, 0, 240);
        } else {
            lv_obj_add_flag(questionLeft, LV_OBJ_FLAG_HIDDEN);
            lv_obj_align(questionRight, LV_ALIGN_TOP_MID, 0, 240);
        }
    }
    if (labelQuestionLeft != NULL && left != NULL) {
        lv_label_set_text(labelQuestionLeft, left);
        FitLabel(labelQuestionLeft, lv_font24.font, 0, 0, 146, 0);
        lv_obj_update_layout(questionLeft);
        FitButton(questionLeft, labelQuestionLeft, 2, 0, 146, 60);
    }
    if (labelQuestionRight != NULL && right != NULL) {
        lv_label_set_text(labelQuestionRight, right);
        FitLabel(labelQuestionRight, lv_font24.font, 0, 0, 146, 0);
        lv_obj_update_layout(questionRight);
        FitButton(questionRight, labelQuestionRight, 2, 0, 146, 60);
    }
    for (int i = 0; i <= 1; i++) {
        if (actions != NULL && actions[i] != NULL) {
            questionActions[i] = actions[i];
        } else {
            questionActions[i] = NULL;
        }
    }
    HideSideBar();
}

static void ui_event_question(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    switch (code) {
    case LV_EVENT_CLICKED: {
        const char *key = lv_event_get_user_data(e);
        switch (*key) {
        case '1':
            if (questionActions[0] != NULL) {
                questionActions[0]();
            }
            break;
        case '2':
            if (questionActions[1] != NULL) {
                questionActions[1]();
            }
            break;
        default:
            break;
        }
        break;
    }
    default:
        break;
    }
}

void CloseSelftestMsgbox(void)
{
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:2830", "close selftest_messagebox");
    if (question != NULL) {
        lv_obj_add_flag(question, LV_OBJ_FLAG_HIDDEN);
    }
    if (lv_layer_top() != NULL) {
        lv_obj_clear_flag(lv_layer_top(), LV_OBJ_FLAG_CLICKABLE);
    }
    if (questionText != NULL) {
        lv_label_set_text(questionText, "");
        lv_obj_set_style_text_line_space(questionText, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (questionPanel != NULL) {
        lv_obj_set_width(questionPanel, 470);
    }
    if (questionText != NULL) {
        lv_obj_set_width(questionText, 362);
    }
    if (questionTitle != NULL) {
        lv_label_set_text(questionTitle, "");
    }
    if (questionLeft != NULL) {
        lv_obj_align(questionLeft, LV_ALIGN_TOP_LEFT, 40, 240);
        lv_obj_clear_flag(questionLeft, LV_OBJ_FLAG_HIDDEN);
    }
    if (questionRight != NULL) {
        lv_obj_align(questionRight, LV_ALIGN_TOP_RIGHT, -40, 240);
        lv_obj_clear_flag(questionRight, LV_OBJ_FLAG_HIDDEN);
    }
    ShowSideBar();
}

static void PaintSideBar(unsigned int from, unsigned int to, lv_obj_t *button)
{
    lv_obj_t *parent = lv_obj_get_parent(button);
    switch (from) {
    case 0:
        lv_obj_set_style_bg_img_src(lv_obj_get_child(parent, 0), &ui_img_shared_80x96_3,
                                    LV_PART_MAIN | LV_STATE_DEFAULT);
        break;
    case 1:
        lv_obj_set_style_bg_img_src(lv_obj_get_child(parent, 1), &ui_img_shared_80x96_5,
                                    LV_PART_MAIN | LV_STATE_DEFAULT);
        break;
    case 2:
        lv_obj_set_style_bg_img_src(lv_obj_get_child(parent, 2), &ui_img_shared_80x96_1,
                                    LV_PART_MAIN | LV_STATE_DEFAULT);
        break;
    case 3:
        lv_obj_set_style_bg_img_src(lv_obj_get_child(parent, 3), &ui_img_shared_80x96_9,
                                    LV_PART_MAIN | LV_STATE_DEFAULT);
        break;
    case 4:
        lv_obj_set_style_bg_img_src(lv_obj_get_child(parent, 4), &ui_img_shared_80x96_7,
                                    LV_PART_MAIN | LV_STATE_DEFAULT);
        break;
    default:
        lv_obj_set_style_bg_img_src(lv_obj_get_child(parent, 0), &ui_img_shared_80x96_3,
                                    LV_PART_MAIN | LV_STATE_DEFAULT);
        break;
    }
    switch (to) {
    case 0:
        lv_obj_set_style_bg_img_src(button, &ui_img_shared_80x96_4, LV_PART_MAIN | LV_STATE_DEFAULT);
        break;
    case 1:
        lv_obj_set_style_bg_img_src(button, &ui_img_shared_80x96_6, LV_PART_MAIN | LV_STATE_DEFAULT);
        break;
    case 2:
        lv_obj_set_style_bg_img_src(button, &ui_img_shared_80x96_2, LV_PART_MAIN | LV_STATE_DEFAULT);
        break;
    case 3:
        lv_obj_set_style_bg_img_src(button, &ui_img_shared_80x96_10, LV_PART_MAIN | LV_STATE_DEFAULT);
        break;
    case 4:
        lv_obj_set_style_bg_img_src(button, &ui_img_shared_80x96_8, LV_PART_MAIN | LV_STATE_DEFAULT);
        break;
    default:
        lv_obj_set_style_bg_img_src(lv_obj_get_child(parent, 0), &ui_img_shared_80x96_4,
                                    LV_PART_MAIN | LV_STATE_DEFAULT);
        break;
    }
}

static void ui_event_sideBar(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    unsigned int page = (unsigned int)lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        if (IsWaiting()) {
            return;
        }
        if (page == 0) {
            ChangePage(PAGE_PRINT_HOME);
            if (systemState.fault.code != 0 && shownError.code != 0) {
                logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:2908", "errorcodeInfo,%d", shownError.code);
                HideErrorMsgbox();
                ShowErrorMsgbox(shownError);
            }
        } else {
            ChangePage(page);
        }
        PaintSideBar(selectedPage, page, target);
        selectedPage = page;
    }
}

void CreateSideBar(void)
{
    sideBar = lv_obj_create(lv_layer_top());
    lv_obj_set_width(sideBar, 80);
    lv_obj_set_height(sideBar, 480);
    lv_obj_set_style_pad_all(sideBar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(sideBar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_width(sideBar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(sideBar, lv_color_hex(0x1C1C1E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *home = lv_btn_create(sideBar);
    lv_obj_set_width(home, 76);
    lv_obj_set_height(home, 92);
    lv_obj_set_pos(home, 2, 2);
    lv_obj_add_flag(home, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_bg_img_src(home, &ui_img_shared_80x96_3, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(home, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(home, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(home, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(home, lv_color_hex(0x1C1C1E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(home, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(home, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(home, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *move = lv_btn_create(sideBar);
    lv_obj_set_width(move, 76);
    lv_obj_set_height(move, 92);
    lv_obj_set_pos(move, 2, 98);
    lv_obj_add_flag(move, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_bg_img_src(move, &ui_img_shared_80x96_5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(move, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(move, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(move, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(move, lv_color_hex(0x1C1C1E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(move, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(move, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(move, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *files = lv_btn_create(sideBar);
    lv_obj_set_width(files, 76);
    lv_obj_set_height(files, 92);
    lv_obj_set_pos(files, 2, 194);
    lv_obj_add_flag(files, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_bg_img_src(files, &ui_img_shared_80x96_1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(files, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(files, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(files, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(files, lv_color_hex(0x1C1C1E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(files, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(files, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(files, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *settings = lv_btn_create(sideBar);
    lv_obj_set_width(settings, 76);
    lv_obj_set_height(settings, 92);
    lv_obj_set_pos(settings, 2, 290);
    lv_obj_add_flag(settings, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_bg_img_src(settings, &ui_img_shared_80x96_9, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(settings, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(settings, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(settings, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(settings, lv_color_hex(0x1C1C1E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(settings, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(settings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(settings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *service = lv_btn_create(sideBar);
    lv_obj_set_width(service, 76);
    lv_obj_set_height(service, 92);
    lv_obj_set_pos(service, 2, 386);
    lv_obj_add_flag(service, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_bg_img_src(service, &ui_img_shared_80x96_7, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(service, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(service, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(service, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(service, lv_color_hex(0x1C1C1E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(service, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(service, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(service, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(service, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    maintenancePoint = lv_obj_create(service);
    lv_obj_set_width(maintenancePoint, 6);
    lv_obj_set_height(maintenancePoint, 6);
    lv_obj_set_x(maintenancePoint, 55);
    lv_obj_set_y(maintenancePoint, 26);
    lv_obj_set_style_radius(maintenancePoint, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(maintenancePoint, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(maintenancePoint, lv_color_hex(0xFF4848), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(maintenancePoint, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(maintenancePoint, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(maintenancePoint, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(home, ui_event_sideBar, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(move, ui_event_sideBar, LV_EVENT_CLICKED, (void *)1);
    lv_obj_add_event_cb(files, ui_event_sideBar, LV_EVENT_CLICKED, (void *)2);
    lv_obj_add_event_cb(settings, ui_event_sideBar, LV_EVENT_CLICKED, (void *)3);
    lv_obj_add_event_cb(service, ui_event_sideBar, LV_EVENT_CLICKED, (void *)4);
    SelectSideBar(0);
}

void HideSideBar(void)
{
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:3038", "hiddenbtnlist top: %p", sideBar);
    if (sideBar != NULL) {
        lv_obj_add_flag(sideBar, LV_OBJ_FLAG_HIDDEN);
    }
}

void ShowSideBar(void)
{
    if (!isSideBarBlocked && !isFirstStart && !isBlockedBySettings && !isBlockedByDialog && !IsMachineTest() &&
        !IsFactoryTest() && !IsSelftestAllShown()) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:3049", "showbtnlist top: %p", sideBar);
        if (sideBar != NULL) {
            lv_obj_clear_flag(sideBar, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void BlockSideBarBySettings(void)
{
    isBlockedBySettings = true;
}

void FreeSideBarFromSettings(void)
{
    isBlockedBySettings = false;
}

void ShowSideBarMaintenance(bool due)
{
    if (maintenancePoint == NULL) {
        return;
    }
    if (due) {
        lv_obj_clear_flag(maintenancePoint, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(maintenancePoint, LV_OBJ_FLAG_HIDDEN);
    }
}

void SelectSideBar(int page)
{
    switch (page) {
    case 0:
        PaintSideBar(selectedPage, 0, lv_obj_get_child(sideBar, 0));
        selectedPage = 0;
        break;
    case 1:
        PaintSideBar(selectedPage, 1, lv_obj_get_child(sideBar, 1));
        selectedPage = 1;
        break;
    case 2:
        PaintSideBar(selectedPage, 2, lv_obj_get_child(sideBar, 2));
        selectedPage = 2;
        break;
    case 3:
        PaintSideBar(selectedPage, 3, lv_obj_get_child(sideBar, 3));
        selectedPage = 3;
        break;
    case 4:
        PaintSideBar(selectedPage, 4, lv_obj_get_child(sideBar, 4));
        selectedPage = 4;
        break;
    default:
        break;
    }
}

static void ShowErrorPoint(void)
{
    if (sideBar == NULL) {
        logcImpl(3, "k1_horizontal_ui/ui_Screen_Widgets.c:3114", "ui_ScreenTop is NULL");
    } else {
        if (IsPrintHomeShown()) {
            return;
        }
        lv_obj_t *point = lv_obj_create(sideBar);
        lv_obj_set_size(point, 8, 8);
        lv_obj_align(point, LV_ALIGN_TOP_LEFT, 54, 23);
        lv_obj_set_style_bg_color(point, lv_color_hex(0xF13A12), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(point, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_radius(point, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
}

static void HideErrorPoint(void)
{
    if (sideBar == NULL) {
        logcImpl(3, "k1_horizontal_ui/ui_Screen_Widgets.c:3133", "ui_ScreenTop is NULL");
        return;
    }
    for (int i = lv_obj_get_child_cnt(sideBar) - 1; i >= 0; i--) {
        lv_obj_t *child = lv_obj_get_child(sideBar, i);
        lv_coord_t radius = lv_obj_get_style_radius(child, 0);
        lv_coord_t width = lv_obj_get_width(child);
        lv_coord_t height = lv_obj_get_height(child);
        if (width == height && width == radius * 2) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:3146", "r:%d w:%d h:%d i%d", radius, width, height, i);
            lv_obj_del(child);
        }
    }
    lv_obj_update_layout(sideBar);
}

int ShowErrorMsgbox(ErrorInfo info)
{
    if (lv_layer_top() == NULL) {
        return 0;
    }
    char path[1024] = {0};
    if (errorMsgbox == NULL) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:3172", "Errormsgbox create success.");
        lv_obj_t *back = lv_obj_create(lv_layer_top());
        if (back == NULL) {
            return 0;
        }
        lv_obj_set_width(back, 800);
        lv_obj_set_height(back, 480);
        lv_obj_align(back, LV_ALIGN_TOP_LEFT, 0, 0);
        lv_obj_add_flag(back, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_radius(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(back, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_add_event_cb(back, ui_event_errorBackground, LV_EVENT_CLICKED, NULL);
        lv_obj_t *panel = lv_obj_create(back);
        if (panel == NULL) {
            lv_obj_del(back);
            return 0;
        }
        lv_obj_set_width(panel, 710);
        lv_obj_set_height(panel, LV_SIZE_CONTENT);
        lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_align(panel, LV_ALIGN_TOP_LEFT, 80, 5);
        lv_obj_set_style_radius(panel, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(panel, lv_color_hex(0x333435), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(panel, 220, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(panel, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(panel, lv_color_hex(0x3B3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_flex_flow(panel, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(panel, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
        lv_obj_set_style_pad_row(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *top = lv_obj_create(panel);
        if (top == NULL) {
            lv_obj_del(back);
            return 0;
        }
        lv_obj_set_width(top, 710);
        lv_obj_set_height(top, LV_SIZE_CONTENT);
        lv_obj_clear_flag(top, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_align(top, LV_ALIGN_TOP_LEFT, 80, 5);
        lv_obj_set_style_radius(top, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(top, lv_color_hex(0x333435), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(top, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(top, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(top, lv_color_hex(0x3B3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(top, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_row(top, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *titleBox = lv_obj_create(top);
        if (titleBox == NULL) {
            lv_obj_del(back);
            return 0;
        }
        lv_obj_set_width(titleBox, 583);
        lv_obj_set_height(titleBox, 55);
        lv_obj_set_style_bg_opa(titleBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(titleBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(titleBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *picture = lv_img_create(titleBox);
        if (picture == NULL) {
            lv_obj_del(back);
            return 0;
        }
        lv_obj_set_size(picture, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_align(picture, LV_ALIGN_TOP_LEFT, 15, 11);
        lv_obj_add_flag(picture, LV_OBJ_FLAG_ADV_HITTEST);
        lv_obj_clear_flag(picture, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(picture, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(picture, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *title = lv_label_create(titleBox);
        if (title == NULL) {
            lv_obj_del(back);
            return 0;
        }
        lv_obj_set_width(title, LV_SIZE_CONTENT);
        lv_obj_set_height(title, LV_SIZE_CONTENT);
        lv_obj_set_style_text_color(title, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(title, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *textBox = lv_obj_create(top);
        if (textBox == NULL) {
            lv_obj_del(back);
            return 0;
        }
        lv_obj_set_width(textBox, 583);
        lv_obj_set_height(textBox, LV_SIZE_CONTENT);
        lv_obj_set_y(textBox, 55);
        lv_obj_set_style_bg_opa(textBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(textBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(textBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *message = lv_label_create(textBox);
        if (message == NULL) {
            lv_obj_del(back);
            return 0;
        }
        lv_obj_set_width(message, 510);
        lv_obj_set_height(message, LV_SIZE_CONTENT);
        lv_obj_align(message, LV_ALIGN_TOP_LEFT, 63, -3);
        lv_label_set_long_mode(message, LV_LABEL_LONG_WRAP);
        lv_obj_set_style_text_color(message, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(message, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *qrcode = lv_qrcode_create(top, 100, lv_color_hex(0xFFFFFF), lv_color_hex(0x2D2E31));
        if (qrcode == NULL) {
            lv_obj_del(back);
            return 0;
        }
        lv_obj_set_width(qrcode, 100);
        lv_obj_set_height(qrcode, 100);
        lv_obj_align(qrcode, LV_ALIGN_TOP_RIGHT, -17, 15);
        lv_obj_add_flag(qrcode, LV_OBJ_FLAG_ADV_HITTEST);
        lv_obj_clear_flag(qrcode, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_t *buttons = lv_obj_create(panel);
        if (buttons == NULL) {
            lv_obj_del(back);
            return 0;
        }
        lv_obj_set_width(buttons, 710);
        lv_obj_set_height(buttons, 42);
        lv_obj_set_style_bg_opa(buttons, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(buttons, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(buttons, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *button1 = lv_label_create(buttons);
        if (button1 == NULL) {
            lv_obj_del(back);
            return 0;
        }
        lv_obj_set_width(button1, LV_SIZE_CONTENT);
        lv_obj_set_height(button1, LV_SIZE_CONTENT);
        lv_obj_align(button1, LV_ALIGN_BOTTOM_RIGHT, -30, -9);
        lv_label_set_long_mode(button1, LV_LABEL_LONG_SCROLL_CIRCULAR);
        lv_obj_set_style_text_color(button1, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(button1, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_add_flag(button1, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_ext_click_area(button1, 20);
        lv_obj_add_event_cb(button1, ui_event_errorButton, LV_EVENT_CLICKED, &shownError);
        lv_obj_t *button2 = lv_label_create(buttons);
        if (button2 == NULL) {
            lv_obj_del(back);
            return 0;
        }
        lv_obj_set_width(button2, LV_SIZE_CONTENT);
        lv_obj_set_height(button2, LV_SIZE_CONTENT);
        lv_obj_set_style_text_align(button2, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(button2, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(button2, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_add_flag(button2, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(button2, ui_event_errorButton, LV_EVENT_CLICKED, &shownError);
        lv_obj_t *button3 = lv_label_create(buttons);
        if (button3 == NULL) {
            lv_obj_del(back);
            return 0;
        }
        lv_obj_set_width(button3, LV_SIZE_CONTENT);
        lv_obj_set_height(button3, LV_SIZE_CONTENT);
        lv_obj_set_style_text_align(button3, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(button3, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(button3, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_add_flag(button3, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(button3, ui_event_errorButton, LV_EVENT_CLICKED, &shownError);
        errorMsgbox = back;
        errorPanel = panel;
        errorTitle = title;
        errorPicture = picture;
        errorText = message;
        errorButton1 = button1;
        errorButton2 = button2;
        errorButton3 = button3;
        errorQrcode = qrcode;
    }
    lv_obj_set_parent(errorMsgbox, lv_layer_top());
    lv_obj_clear_flag(errorMsgbox, LV_OBJ_FLAG_HIDDEN);
    memset(&shownError, 0, sizeof(shownError));
    memcpy(&shownError, &info, sizeof(shownError));
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "errorTips.png");
    switch (info.level) {
    case 1:
        if (deviceModel != 1013 && deviceModel != 1016 && deviceModel != 1015 && deviceModel != 1014 &&
            deviceModel != 1017 && deviceModel != 1018) {
            lv_obj_set_style_text_color(errorButton3, lv_color_hex(0x42BDD8), LV_PART_MAIN | LV_STATE_DEFAULT);
        }
        snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "warningTips.png");
        lv_img_set_src(errorPicture, path);
        break;
    case 2:
        if (deviceModel != 1013 && deviceModel != 1016 && deviceModel != 1015 && deviceModel != 1014 &&
            deviceModel != 1017 && deviceModel != 1018) {
            lv_obj_set_style_text_color(errorButton3, lv_color_hex(0xFFAB49), LV_PART_MAIN | LV_STATE_DEFAULT);
        }
        lv_img_set_src(errorPicture, path);
        break;
    case 3:
        if (deviceModel != 1013 && deviceModel != 1016 && deviceModel != 1015 && deviceModel != 1014 &&
            deviceModel != 1017 && deviceModel != 1018) {
            lv_obj_set_style_text_color(errorButton3, lv_color_hex(0xFFAB49), LV_PART_MAIN | LV_STATE_DEFAULT);
        }
        lv_img_set_src(errorPicture, path);
        break;
    default:
        if (deviceModel != 1013 && deviceModel != 1016 && deviceModel != 1015 && deviceModel != 1014 &&
            deviceModel != 1017 && deviceModel != 1018) {
            lv_obj_set_style_text_color(errorButton3, lv_color_hex(0xFFAB49), LV_PART_MAIN | LV_STATE_DEFAULT);
        }
        lv_img_set_src(errorPicture, path);
        break;
    }
    lv_obj_align_to(errorTitle, errorPicture, LV_ALIGN_OUT_RIGHT_TOP, 4, 2);
    lv_label_set_text_fmt(errorTitle, "[%s]", info.title);
    lv_qrcode_update(errorQrcode, info.url, strlen(info.url));
    lv_label_set_text(errorText, info.text);
    lv_label_set_text(errorButton1, info.buttons[0]);
    lv_label_set_text(errorButton2, info.buttons[1]);
    lv_obj_align_to(errorButton2, errorButton1, LV_ALIGN_OUT_LEFT_MID, -50, 0);
    lv_label_set_text(errorButton3, info.buttons[2]);
    lv_obj_align_to(errorButton3, errorButton2, LV_ALIGN_OUT_LEFT_MID, -50, 0);
    lv_obj_update_layout(errorPanel);
    return 0;
}

bool FreeErrorMsgbox(lv_obj_t ***widgetsMsgbox)
{
    if (widgetsMsgbox == NULL || *widgetsMsgbox == NULL) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:3444", "error message is NULL.");
        return false;
    }
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:3448", "error message start delete.");
    if (**widgetsMsgbox != NULL) {
        lv_obj_del(**widgetsMsgbox);
        **widgetsMsgbox = NULL;
    }
    lv_mem_free(*widgetsMsgbox);
    *widgetsMsgbox = NULL;
    return true;
}

static void ResumePrint(void)
{
    extern int UndeclaredIsCfsEnabled() __asm__("IsCfsEnabled"); /* stock calls it without its prototype */
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:3464",
             "material_seneor=%c, print_home_is_ignore_filament_sensor=%d,getUsingCfsToPrintFlag=%d",
             filamentSensorState, PrintHomeIsStarting(), UndeclaredIsCfsEnabled());
    if (filamentSensorState == '4' && !PrintHomeIsStarting() && UndeclaredIsCfsEnabled() == 0) {
        PrintHomeSetFilamentRunout(1, 0);
        return;
    }
    if (IsNoFilamentLoaded() && !PrintHomeIsStarting() && UndeclaredIsCfsEnabled()) {
        PrintHomeSetFilamentRunout(1, 0);
        return;
    }
    if (AxisMoveGetFilamentAction() != 0) {
        if (AxisMoveGetFilamentAction() == 1) {
            ShowMsgbox(textLoadingFilamentPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
        } else {
            ShowMsgbox(textUnloadingFilamentPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
        }
        return;
    }
    if (hasCfs && IsFilamentMoving()) {
        ShowMsgbox(textExtrusionOfRetractionInProgressUnable[GetLanguage()], NULL, 2000, lv_scr_act());
        return;
    }
    CmdResumePrint();
}

static void ShowHelpQrcode(char *url)
{
    if (url == NULL || *url == 0) {
        return;
    }
    lv_obj_t *back = lv_obj_create(lv_layer_top());
    lv_obj_set_width(back, 800);
    lv_obj_set_height(back, 480);
    lv_obj_align(back, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_set_style_radius(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(back, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(back, 204, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *panel = lv_obj_create(back);
    lv_obj_set_width(panel, 418);
    lv_obj_set_height(panel, 429);
    lv_obj_align(panel, LV_ALIGN_TOP_MID, 0, 26);
    lv_obj_set_style_radius(panel, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *qrcode = lv_qrcode_create(panel, 180, lv_color_hex(0xFFFFFF), lv_color_hex(0x2D2E31));
    lv_obj_set_width(qrcode, 180);
    lv_obj_set_height(qrcode, 180);
    lv_obj_align(qrcode, LV_ALIGN_TOP_MID, 0, 70);
    lv_qrcode_update(qrcode, url, strlen(url));
    lv_obj_t *hint = lv_label_create(panel);
    lv_obj_set_width(hint, 349);
    lv_obj_set_height(hint, 70);
    lv_obj_align_to(hint, qrcode, LV_ALIGN_OUT_BOTTOM_MID, 0, 15);
    lv_label_set_text(hint, textScanTheQRCodeToView[GetLanguage()]);
    lv_obj_set_style_text_color(hint, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(hint, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *ok = lv_btn_create(panel);
    lv_obj_set_width(ok, 146);
    lv_obj_set_height(ok, 60);
    lv_obj_align(ok, LV_ALIGN_TOP_MID, 0, 328);
    lv_obj_set_style_radius(ok, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(ok, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ok, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(ok, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(ok, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(ok, ui_event_helpOK, LV_EVENT_CLICKED, back);
    lv_obj_t *okLabel = lv_label_create(ok);
    lv_obj_set_width(okLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(okLabel, LV_SIZE_CONTENT);
    lv_obj_set_align(okLabel, LV_ALIGN_CENTER);
    lv_label_set_text(okLabel, textOK_2[GetLanguage()]);
    lv_obj_set_style_text_color(okLabel, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(okLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(okLabel, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
}

static void ui_event_helpOK(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *userData = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED && userData != NULL) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:3563", "QRcodeBg msgbox close");
        lv_obj_del(userData);
    }
}

static void HideErrorMsgbox(void)
{
    if (errorMsgbox != NULL) {
        lv_obj_add_flag(errorMsgbox, LV_OBJ_FLAG_HIDDEN);
    }
}

static void ui_event_errorBackground(lv_event_t *e)
{
    (void)e;
    if (IsPrintHomeShown()) {
        return;
    }
    ShowErrorPoint();
    HideErrorMsgbox();
}

static void ui_event_errorButton(lv_event_t *e)
{
    ErrorInfo *info = lv_event_get_user_data(e);
    lv_obj_t *target = lv_event_get_target(e);
    bool isRetry = false;
    if (strcmp(lv_label_get_text(target), textStopPrinting[GetLanguage()]) == 0) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:3613", "error msgbox btn option: stop print");
        if (info->code == 115) {
            CmdStopAfterPowerLoss();
        } else {
            SetPrinterItem(UI_SET_PRINT_CONTROL, 2, "1");
        }
    } else if (strcmp(lv_label_get_text(target), textResumePrinting[GetLanguage()]) == 0) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:3624", "error msgbox btn option: resume print");
        if (info->code == 115) {
            if ((deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1015 || deviceModel == 1014 ||
                 deviceModel == 1017 || deviceModel == 1018) &&
                !systemState.motorLoss) {
                ShowMsgbox(textMotorInitializationFailed[GetLanguage()], NULL, 1000, lv_layer_top());
                return;
            }
            CmdResumeAfterPowerLoss();
        } else {
            ResumePrint();
        }
    } else if (strcmp(lv_label_get_text(target), textOK_3[GetLanguage()]) == 0) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:3644", "error msgbox btn option: confirm");
        if (info->code > 2830 && info->code <= 2931) {
            CmdRestart(5);
        } else if (info->code > 2780 && info->code <= 2830) {
            CmdRestart(4);
        }
    } else if (strcmp(lv_label_get_text(target), textRetry[GetLanguage()]) == 0) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:3665", "error msgbox btn option: Retry");
        isRetry = true;
        CmdClearFaultCode(shownError.code);
        CmdClearFault();
        if (info->code > 2830 && info->code <= 2931) {
            CmdRestart(3);
        } else if (info->code > 2780 && info->code <= 2830) {
            CmdRestart(4);
            if (info->code == 2784) {
                ResumePrint();
            }
        } else if (IsPrintPaused()) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:3689", "Retry option is continue print");
            ResumePrint();
        }
    } else if (strcmp(lv_label_get_text(target), textRefill[GetLanguage()]) == 0) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:3696", "error msgbox btn option: to filament");
        AxisMoveSelectTab(2);
        ChangePage(PAGE_AXIS_MOVE);
    } else if (strcmp(lv_label_get_text(target), textHelp[GetLanguage()]) == 0) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:3701", "error msgbox btn option: help");
        char url[256] = {0};
        char name[12] = {0};
        int length = GetFaultName(name, 11, info->code, 1);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:3707",
                 "get error title string res:%d, title : %s, error : %d", length, name, info->code);
        if (GetLanguage() == 0) {
            if (length > 0) {
                snprintf(url, sizeof(url), "%s/%s", "https://wiki.creality.com/zh/printers-general-documents", name);
            } else {
                snprintf(url, sizeof(url), "%s", "https://wiki.creality.com/zh/printers-general-documents");
            }
        } else if (length > 0) {
            snprintf(url, sizeof(url), "%s/%s", "https://wiki.creality.com/en/printers-general-documents", name);
        } else {
            snprintf(url, sizeof(url), "%s", "https://wiki.creality.com/en/printers-general-documents");
        }
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:3722", "wiki is:%s", url);
        ShowHelpQrcode(url);
        return;
    }
    if (!isRetry) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:3731", "send_clear_error_first %d", isRetry);
        CmdClearFaultCode(shownError.code);
        CmdClearFault();
    }
    if (shownError.code != 0) {
        HideErrorPoint();
        memset(&shownError, 0, sizeof(shownError));
    }
    systemState.fault.code = 0;
    HideErrorMsgbox();
}

void EnterErrorMsgbox(int code, int k1Code, const char *text)
{
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:3752", "enter the errormsgbox.error code :%d,%d,%s", code, k1Code,
             text);
    ErrorInfo info = GetErrorInfo(code, text);
    if (code != 0) {
        CmdSendFaultText(info.code, info.text);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:3759",
                 "send_report_fault_code errorcode: %d, MsgboxContent: %s", info.code, info.text);
    }
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:3761", "get errorinfo suceecss");
    int language = GetLanguage();
    (void)language;
    if (info.code != 0) {
        if (info.isKnown) {
            TrackFault(info.code, info.title, text);
        }
        if (info.code == 115) {
            CmdClearFaultCode(info.code);
            CmdClearFault();
        } else if (k1Code == 1003 || k1Code == 1004) {
            CmdClearFaultCode(info.code);
            CmdClearFault();
        } else if (info.code == 2890) {
            struct json_object *root = NULL;
            char slots[32] = {0};
            int box = 0;
            int loaded = 0;
            int mask = 0;
            char *letters[4] = {"A", "B", "C", "D"};
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:3805", "errorinfo.errorcode: %d, error msg : %s",
                     info.code, text != NULL ? text : "(null)");
            if (text == NULL) {
                return;
            }
            root = json_tokener_parse(text);
            if (root != NULL && json_object_is_type(root, json_type_array)) {
                struct json_object *item = json_object_array_get_idx(root, 0);
                struct json_object *item3 = json_object_array_get_idx(root, 1);
                struct json_object *item4 = json_object_array_get_idx(root, 2);
                if (item != NULL) {
                    box = json_object_get_int(item);
                }
                if (item3 != NULL) {
                    loaded = json_object_get_int(item3);
                }
                if (item4 != NULL) {
                    mask = json_object_get_int(item4);
                    if (mask != 0) {
                        int i = 0;
                        for (i = 0; i <= 3; i++) {
                            if (((mask & loaded) >> i & 1) != 0) {
                                if (slots[0] != '\0') {
                                    strcat(slots, ",");
                                }
                                char slot[8] = {0};
                                snprintf(slot, sizeof(slot), "%d%s", box, letters[i]);
                                strcat(slots, slot);
                            }
                        }
                    }
                }
            }
            if (root != NULL) {
                json_object_put(root);
            }
            char message[256] = {0};
            snprintf(message, sizeof(message), textTheRFIDTagOfTheFilament[GetLanguage()],
                     slots[0] != '\0' ? slots : "");
            ShowMsgbox(message, NULL, 3000, lv_scr_act());
            CmdClearFaultCode(info.code);
            CmdClearFault();
            return;
        } else {
            if (systemState.printState == 0) {
                if (info.code == 2585 || info.code == 2586 || info.code == 2587) {
                    ShowMsgbox(textCoordinateOverrun[GetLanguage()], NULL, 1000, lv_scr_act());
                    CmdClearFaultCode(info.code);
                    CmdClearFault();
                    return;
                } else if (info.code == 2095 || info.code == 2211) {
                    ShowMsgbox(info.text, NULL, 1000, lv_scr_act());
                    CmdClearFaultCode(info.code);
                    CmdClearFault();
                    return;
                }
            }
            if (systemState.fault.code != 0) {
                if (systemState.fault.code == info.code && strlen(systemState.fault.text) != 0 && text != NULL &&
                    strcmp(systemState.fault.text, text) == 0) {
                    return;
                }
                openErrors++;
                ErrorInfo shown = GetErrorInfo(systemState.fault.code, NULL);
                if (info.code == 2060) {
                    logcImpl(2, "k1_horizontal_ui/ui_Screen_Widgets.c:3904", "the new errorcode is 2060, exit");
                    return;
                }
                if (shown.level > info.level) {
                    logcImpl(2, "k1_horizontal_ui/ui_Screen_Widgets.c:3909", "There is a higher error level code");
                    return;
                }
                HideErrorMsgbox();
                ShowErrorMsgbox(info);
            } else {
                HideErrorMsgbox();
                ShowErrorMsgbox(info);
                openErrors++;
            }
            systemState.fault.code = code;
            memset(systemState.fault.text, 0, sizeof(systemState.fault.text));
            if (text != NULL) {
                strncpy(systemState.fault.text, text, sizeof(systemState.fault.text) - 1);
            }
            if (IsMaintenanceDue() == 0 && openErrors > 0) {
                ShowSideBarMaintenance(true);
            }
        }
    } else {
        if (systemState.fault.code != 0) {
            HideErrorMsgbox();
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:3960", "Reset ErrorCode");
            systemState.fault.code = 0;
        }
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:3963", "don't create errorinfo msgbox suceecss");
        openErrors--;
        if (openErrors < 0) {
            openErrors = 0;
        }
        if (IsMaintenanceDue() == 0 && openErrors <= 0) {
            ShowSideBarMaintenance(false);
        }
    }
}

static void AddButtons(ErrorInfo *info, bool isSetup, bool isPrinting)
{
    unsigned char language = GetLanguage();
    if (isSetup) {
        strcat(info->buttons[0], textOK_3[language]);
    } else if (isPrinting) {
        if (info->level == 2) {
            strcat(info->buttons[0], textOK_3[language]);
            strcat(info->buttons[1], textRetry[language]);
        } else {
            strcat(info->buttons[0], textOK_3[language]);
        }
    } else if (info->level == 3) {
        strcat(info->buttons[0], textResumePrinting[language]);
        strcat(info->buttons[1], textStopPrinting[language]);
    } else {
        strcat(info->buttons[0], textOK_3[language]);
    }
}

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-truncation" /* stock leaves room for 64, not for any name of a motor */
ErrorInfo GetErrorInfo(int code, const char *text)
{
    unsigned char language = GetLanguage();
    bool isPrinting = false;
    bool isSetup = false;
    ErrorInfo info = {0};
    info.code = code;
    if (code == 0) {
        return info;
    }
    info.isKnown = true;
    if (!IsPrintIdle()) {
        isPrinting = true;
    }
    if (isFirstStart) {
        isSetup = true;
    }
    char motor[256] = {0};
    char title[64] = {0};
    if (code > 2780 && code <= 2830) {
        if (text == NULL) {
            info.isKnown = false;
            return info;
        }
        struct json_object *root = json_tokener_parse(text);
        if (root != NULL) {
            if (code == 2798) {
                int count = json_object_array_length(root);
                for (int i = 0; i < count; i++) {
                    struct json_object *item = json_object_array_get_idx(root, i);
                    if (i == count - 1) {
                        strcat(motor, json_object_get_string(item));
                    } else {
                        strcat(motor, json_object_get_string(item));
                        strcat(motor, ",");
                    }
                }
                logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:4062", "buff:%s", motor);
            } else if (code == 2803) {
                int count = json_object_array_length(root);
                for (int i = 0; i < count; i++) {
                    struct json_object *item = json_object_array_get_idx(root, i);
                    if (i == count - 1) {
                        strcat(motor, json_object_get_string(item));
                    } else {
                        strcat(motor, json_object_get_string(item));
                        strcat(motor, ",");
                    }
                }
                logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:4080", "2803 buff:%s", motor);
            } else {
                struct json_object *item = json_object_array_get_idx(root, 0);
                if (item != NULL) {
                    strncpy(motor, json_object_get_string(item), 255);
                }
            }
        }
        json_object_put(root);
    }
    char url[256] = {0};
    char name[12] = {0};
    int length = GetFaultName(name, 11, code, 1);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:4097", "get error title res:%d, title : %s, error : %d", length,
             name, code);
    if (GetLanguage() == 0) {
        if (length > 0) {
            snprintf(url, sizeof(url), "%s/%s", "https://wiki.creality.com/zh/printers-general-documents", name);
        } else {
            snprintf(url, sizeof(url), "%s", "https://wiki.creality.com/zh/printers-general-documents");
        }
    } else if (length > 0) {
        snprintf(url, sizeof(url), "%s/%s", "https://wiki.creality.com/en/printers-general-documents", name);
    } else {
        snprintf(url, sizeof(url), "%s", "https://wiki.creality.com/en/printers-general-documents");
    }
    {
        snprintf(info.url, 256, "%s", url);
    }
    switch (code) {
    case 100:
    case 102:
        snprintf(title, sizeof(title), "%s%04d", "XD", info.code);
        strcat(info.title, title);
        strcat(info.text, textFileExceptionPleaseRetry[language]);
        info.level = 1;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 101:
        snprintf(title, sizeof(title), "%s%04d", "AC", info.code);
        strcat(info.title, title);
        strcat(info.text, textAPrintQualityIssueHasBeen[language]);
        info.level = 2;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 103:
        snprintf(title, sizeof(title), "%s%04d", "AC", info.code);
        strcat(info.title, title);
        strcat(info.text, textDetectedAIssueWithThePrint_1[language]);
        info.level = 2;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 104:
        snprintf(title, sizeof(title), "%s%04d", "AC", info.code);
        strcat(info.title, title);
        strcat(info.text, textForeignObjectDetectedOnThePrinting[language]);
        info.level = 2;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 109:
        snprintf(title, sizeof(title), "%s%04d", "CF", info.code);
        strcat(info.title, title);
        strcat(info.text, textAbnormalHeatBreakFan[language]);
        info.level = 2;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 110:
        snprintf(title, sizeof(title), "%s%04d", "BM", info.code);
        strcat(info.title, title);
        strcat(info.text, textMotherboardConnectionFailure[language]);
        info.level = 1;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 111:
        snprintf(title, sizeof(title), "%s%04d", "BM", info.code);
        strcat(info.title, title);
        strcat(info.text, textNozzleConnectionAbnormal[language]);
        info.level = 1;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 112:
        snprintf(title, sizeof(title), "%s%04d", "BM", info.code);
        strcat(info.title, title);
        strcat(info.text, textHotbedConnectionAbnormal[language]);
        info.level = 1;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 114:
        snprintf(title, sizeof(title), "%s%04d", "XD", info.code);
        strcat(info.title, title);
        strcat(info.text, textCrealityCloudGCodeDownloadException[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 115:
        snprintf(title, sizeof(title), "%s%04d", "CM", info.code);
        strcat(info.title, title);
        strcat(info.text, textDetectedUnfinishedTaskDoYouWish[language]);
        info.level = 3;
        AddButtons(&info, isSetup, isPrinting);
        info.isKnown = false;
        break;
    case 116:
        snprintf(title, sizeof(title), "%s%04d", "TR", info.code);
        strcat(info.title, title);
        strcat(info.text, textOutOfFilamentsPrintingPausedNeed[language]);
        info.level = 3;
        strcat(info.buttons[0], textOK_3[language]);
        strcat(info.buttons[1], textRefill[language]);
        info.isKnown = false;
        break;
    case 117:
        snprintf(title, sizeof(title), "%s%04d", "AC", info.code);
        strcat(info.title, title);
        strcat(info.text, textAModelWarpingIssueHasBeen_1[language]);
        info.level = 2;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 119:
        snprintf(title, sizeof(title), "%s%04d", "AC", info.code);
        strcat(info.title, title);
        strcat(info.text, textDetectedWasteChuteIsBlockPlease[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        strcat(info.buttons[1], textRetry[language]);
        break;
    case 120:
        snprintf(title, sizeof(title), "%s%04d", "CA", info.code);
        strcat(info.title, title);
        strcat(info.text, textBeltTensionAbnormalPleaseRerunThe[language]);
        info.level = 2;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 121:
        snprintf(title, sizeof(title), "%s%04d", "FR", info.code);
        strcat(info.title, title);
        strcat(info.text, textCFSFilamentInUseIfA[language]);
        info.level = 2;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 122:
        snprintf(title, sizeof(title), "%s%04d", "FR", info.code);
        strcat(info.title, title);
        strcat(info.text, textSpoolHolderFilamentInUseIf[language]);
        info.level = 2;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 123:
        snprintf(title, sizeof(title), "%s%04d", "AC", info.code);
        strcat(info.title, title);
        strcat(info.text, textDetectedPrintingPlateIsMissingPrinting[language]);
        info.level = 2;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 124:
        snprintf(title, sizeof(title), "%s%04d", "AC", info.code);
        strcat(info.title, title);
        strcat(info.text, textDetectedPrintingPlateIsMissingAnd[language]);
        info.level = 2;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 125:
        snprintf(title, sizeof(title), "%s%04d", "XD", info.code);
        strcat(info.title, title);
        strcat(info.text, textTheCurrentVersionDoesntSupportT[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 126:
        snprintf(title, sizeof(title), "%s%04d", "FS", info.code);
        strcat(info.title, title);
        strcat(info.text, textCFSNotDetected[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        strcat(info.buttons[1], textRetry[language]);
        break;
    case 500:
        snprintf(title, sizeof(title), "%s%04d", "AC", info.code);
        strcat(info.title, title);
        strcat(info.text, textPrintingQualityIssuesDetectedByAI[language]);
        info.level = 1;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 501:
        snprintf(title, sizeof(title), "%s%04d", "TF", info.code);
        strcat(info.title, title);
        strcat(info.text, textHeatBreakFanSpeedDetectedTo[language]);
        info.level = 1;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 502:
        snprintf(title, sizeof(title), "%s%04d", "CF", info.code);
        strcat(info.title, title);
        strcat(info.text, textMainboardFanException[language]);
        info.level = 1;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 503:
        snprintf(title, sizeof(title), "%s%04d", "AC", info.code);
        strcat(info.title, title);
        strcat(info.text, textDetectedAIssueWithThePrint_2[language]);
        info.level = 2;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 504:
        snprintf(title, sizeof(title), "%s%04d", "AC", info.code);
        strcat(info.title, title);
        strcat(info.text, textCurrentFileDoesNotSupportAuto[language]);
        info.level = 1;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 505:
        snprintf(title, sizeof(title), "%s%04d", "AL", info.code);
        strcat(info.title, title);
        strcat(info.text, textAILiDARAnomaly[language]);
        info.level = 1;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 506:
        snprintf(title, sizeof(title), "%s%04d", "AL", info.code);
        strcat(info.title, title);
        strcat(info.text, textAILiDARCalibrationFailure[language]);
        info.level = 1;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 507:
        snprintf(title, sizeof(title), "%s%04d", "AL", info.code);
        strcat(info.title, title);
        strcat(info.text, textAILiDARAlignmentFailure[language]);
        info.level = 1;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 113:
    case 508: {
        if (text == NULL) {
            info.isKnown = false;
            break;
        }
        DiskUsage space = {0};
        struct json_object *root = json_tokener_parse(text);
        if (root != NULL) {
            struct json_object *used = json_object_array_get_idx(root, 0);
            space.usedSize = json_object_get_int64(used);
            struct json_object *total = json_object_array_get_idx(root, 1);
            space.totalSize = json_object_get_int64(total);
            struct json_object *share = json_object_array_get_idx(root, 2);
            space.usedPct = json_object_get_double(share);
        }
        json_object_put(root);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:4407", "used_size = %d, total_size = %d, used_pct = %f",
                 space.usedSize, space.totalSize, space.usedPct);
        char usage[40] = {0};
        snprintf(usage, sizeof(usage), "%.1fG/%.1fG(%d%%)", space.usedSize / 1024.0, space.totalSize / 1024.0,
                 (int)(space.usedPct * 100.0));
        snprintf(title, sizeof(title), "%s%04d", "BS", info.code);
        strcat(info.title, title);
        snprintf(info.text, sizeof(info.text), textCurrentStorageSpaceUsageHasReached[language], usage);
        info.level = 1;
        AddButtons(&info, isSetup, isPrinting);
        break;
    }
    case 509:
        snprintf(title, sizeof(title), "%s%04d", "AC", info.code);
        strcat(info.title, title);
        strcat(info.text, textChamberTempTooHighCameraOff[language]);
        info.level = 1;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 510:
        snprintf(title, sizeof(title), "%s%04d", "AC", info.code);
        strcat(info.title, title);
        strcat(info.text, textCavityCameraFailedToStartTry[language]);
        info.level = 1;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 511:
        snprintf(title, sizeof(title), "%s%04d", "AC", info.code);
        strcat(info.title, title);
        strcat(info.text, textCurrentFileDoesNotSupportFlow[language]);
        info.level = 1;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 512:
        snprintf(title, sizeof(title), "%s%04d", "AC", info.code);
        strcat(info.title, title);
        strcat(info.text, textCurrentFilamentDoesNotSupportFlow[language]);
        info.level = 1;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 513:
        snprintf(title, sizeof(title), "%s%04d", "AC", info.code);
        strcat(info.title, title);
        strcat(info.text, textAutoPACalibrationImageAnomalyPrinting[language]);
        info.level = 1;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 514:
        snprintf(title, sizeof(title), "%s%04d", "AC", info.code);
        strcat(info.title, title);
        strcat(info.text, textAutoPACalibrationFailedPrintingWith_1[language]);
        info.level = 1;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 515:
        snprintf(title, sizeof(title), "%s%04d", "AC", info.code);
        strcat(info.title, title);
        strcat(info.text, textFlowRatioCalibrationImageAnomalyPrinting[language]);
        info.level = 1;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 516:
        snprintf(title, sizeof(title), "%s%04d", "AC", info.code);
        strcat(info.title, title);
        strcat(info.text, textFlowRatioCalibrationFailedPrintingWith[language]);
        info.level = 1;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 517:
        snprintf(title, sizeof(title), "%s%04d", "AC", info.code);
        strcat(info.title, title);
        strcat(info.text, textAutoPACalibrationFailedPrintingWith_2[language]);
        info.level = 1;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 521:
        snprintf(title, sizeof(title), "%s%04d", "AC", info.code);
        strcat(info.title, title);
        strcpy(info.text, textCameraDetectedAsDirtyOrObstructed[language]);
        info.level = 1;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 523:
        snprintf(title, sizeof(title), "%s%04d", "AC", info.code);
        strcat(info.title, title);
        strcat(info.text, textAModelWarpingIssueHasBeen_2[language]);
        info.level = 1;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 526:
        snprintf(title, sizeof(title), "%s%04d", "TF", info.code);
        strcat(info.title, title);
        strcat(info.text, textModelFanSpeedDetectedToBe[language]);
        info.level = 1;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 527:
        snprintf(title, sizeof(title), "%s%04d", "AC", info.code);
        strcat(info.title, title);
        strcat(info.text, textDetectedWasteChuteIsBlock[language]);
        info.level = 1;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 528:
        snprintf(title, sizeof(title), "%s%04d", "FO", info.code);
        strcat(info.title, title);
        strcat(info.text, textPrinterSeemsToBePrintingWithout[language]);
        info.level = 1;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 529:
        snprintf(title, sizeof(title), "%s%04d", "AC", info.code);
        strcat(info.title, title);
        strcat(info.text, textNozzleCameraFailedToStartTry[language]);
        info.level = 1;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 530:
        snprintf(title, sizeof(title), "%s%04d", "CL", info.code);
        strcat(info.title, title);
        strcat(info.text, textTheLevelingSensorDataAbnormalPrinting[language]);
        info.level = 1;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 2022:
    case 2023: {
        if (text == NULL) {
            logcImpl(3, "k1_horizontal_ui/ui_Screen_Widgets.c:4570", "error_msg is NULL, exit");
            info.isKnown = false;
            break;
        }
        char axis[64] = {0};
        char axisTitle[256] = {0};
        struct json_object *root = json_tokener_parse(text);
        if (root != NULL) {
            struct json_object *item = json_object_array_get_idx(root, 0);
            if (item != NULL) {
                strncpy(axis, json_object_get_string(item), 63);
            }
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:4583", "get errorcode info the errorbuff is %s", axis);
        }
        json_object_put(root);
        if (strcmp(axis, "x") == 0 || strcmp(axis, "X") == 0) {
            snprintf(axisTitle, sizeof(axisTitle), "%s%d", "CX", 2573);
            strcat(info.title, axisTitle);
            strcat(info.text, textXAxisHomingAbnormality[language]);
        } else if (strcmp(axis, "y") == 0 || strcmp(axis, "Y") == 0) {
            snprintf(axisTitle, sizeof(axisTitle), "%s%d", "CY", 2577);
            strcat(info.title, axisTitle);
            strcat(info.text, textYAxisHomingAbnormality[language]);
        } else {
            snprintf(axisTitle, sizeof(axisTitle), "%s%d", "CZ", 2581);
            strcat(info.title, axisTitle);
            strcat(info.text, textZAxisHomingAbnormality[language]);
        }
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    }
    case 2095:
        snprintf(title, sizeof(title), "%s%d", "CX", info.code);
        strcat(info.title, title);
        strcat(info.text, textPleaseHomeInBeforeMovingThe[language]);
        info.level = 1;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 2111:
        snprintf(title, sizeof(title), "%s%d", "TE", info.code);
        strcat(info.title, title);
        strcat(info.text, textTheNozzleTemperatureIsBelowThe_2[language]);
        info.level = 2;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 2352:
        snprintf(title, sizeof(title), "%s%d", "CZ", info.code);
        strcat(info.title, title);
        strcat(info.text, textHotbedFailedToReturnToThe[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2355:
        snprintf(title, sizeof(title), "%s%d", "BM", info.code);
        strcat(info.title, title);
        strcat(info.text, textMCUTaskSchedulingFailedPossiblyDue[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2357:
        snprintf(title, sizeof(title), "%s%d", "CL", info.code);
        strcat(info.title, title);
        strcat(info.text, textHotbedFailedToReachTheMaximum[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2509:
        snprintf(title, sizeof(title), "%s%d", "TE", info.code);
        strcat(info.title, title);
        strcat(info.text, textUnableToObtainNozzleTemperatureThe[language]);
        info.level = 2;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 2510:
        snprintf(title, sizeof(title), "%s%d", "CB", info.code);
        strcat(info.title, title);
        strcat(info.text, textHotbedThermistorOpenCircuit[language]);
        info.level = 2;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 2511:
        snprintf(title, sizeof(title), "%s%d", "CT", info.code);
        strcat(info.title, title);
        strcat(info.text, textTheChamberThermistorMayBeOpen[language]);
        info.level = 1;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 2512:
        snprintf(title, sizeof(title), "%s%d", "BM", info.code);
        strcat(info.title, title);
        strcat(info.text, textTheMotherboardTemperatureIsAbnormal[language]);
        info.level = 2;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 2515:
        snprintf(title, sizeof(title), "%s%d", "TE", info.code);
        strcat(info.title, title);
        strcat(info.text, textNozzleTemperatureExceedsLimitThermistorMay[language]);
        info.level = 2;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 2516:
        snprintf(title, sizeof(title), "%s%d", "CB", info.code);
        strcat(info.title, title);
        strcat(info.text, textHotbedThermistorShortCircuit[language]);
        info.level = 2;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 2517:
        snprintf(title, sizeof(title), "%s%d", "CT", info.code);
        strcat(info.title, title);
        strcat(info.text, textTheChamberThermistorMayBeShort[language]);
        info.level = 1;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 2519:
        snprintf(title, sizeof(title), "%s%d", "CP", info.code);
        strcat(info.title, title);
        strcat(info.text, textChamberHeaterFanAbnormalChamberHeating[language]);
        info.level = 1;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 2521:
    case 2522:
    case 2532:
    case 2536:
        snprintf(title, sizeof(title), "%s%d", "CL", 2536);
        strcat(info.title, title);
        strcat(info.text, textTheLevelingSensorMayEncounterHardware[language]);
        info.level = 2;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 2520:
    case 2523:
    case 2524:
    case 2526:
    case 2527:
    case 2529:
    case 2533:
    case 2537:
        snprintf(title, sizeof(title), "%s%d", "CL", 2537);
        strcat(info.title, title);
        strcat(info.text, textTheLevelingSensorMayHaveAn[language]);
        info.level = 2;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 2351:
        snprintf(title, sizeof(title), "%s%d", "CZ", info.code);
        strcat(info.title, title);
        strcat(info.text, textZAxisHomingTimeoutPossibleObstruction[language]);
        info.level = 2;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 2455:
        snprintf(title, sizeof(title), "%s%d", "XD", 2455);
        strcat(info.title, title);
        strcat(info.text, textPrintFileCommandParametersAreAbnormal[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2559:
        snprintf(title, sizeof(title), "%s%d", "CP", info.code);
        strcat(info.title, title);
        strcat(info.text, textChamberHeatingIssuePleaseEnsureThe[language]);
        info.level = 1;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 2562:
        snprintf(title, sizeof(title), "%s%d", "CB", info.code);
        strcat(info.title, title);
        strcat(info.text, textHotbedConnectionAbnormal[language]);
        info.level = 1;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 2564:
        snprintf(title, sizeof(title), "%s%d", "TE", info.code);
        strcat(info.title, title);
        strcat(info.text, textTheNozzleIsNotHeatingAs[language]);
        info.level = 2;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 2565:
        snprintf(title, sizeof(title), "%s%d", "CB", info.code);
        strcat(info.title, title);
        strcat(info.text, textTheHeatBedIsNotHeating[language]);
        info.level = 2;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 2566:
        snprintf(title, sizeof(title), "%s%d", "CX", info.code);
        strcat(info.title, title);
        strcat(info.text, textXAxisMotorDriveAbnormality[language]);
        info.level = 2;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 2567:
        snprintf(title, sizeof(title), "%s%d", "CY", info.code);
        strcat(info.title, title);
        strcat(info.text, textYAxisMotorDriveAbnormality[language]);
        info.level = 2;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 2568:
        snprintf(title, sizeof(title), "%s%d", "CZ", info.code);
        strcat(info.title, title);
        strcat(info.text, textZAxisMotorDriveAbnormality[language]);
        info.level = 2;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 2571:
        snprintf(title, sizeof(title), "%s%d", "XD", info.code);
        strcat(info.title, title);
        strcat(info.text, textPrintFileIsCorrupted[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2573:
        snprintf(title, sizeof(title), "%s%d", "CX", info.code);
        strcat(info.title, title);
        strcat(info.text, textXAxisHomingAbnormality[language]);
        info.level = 2;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 2577:
        snprintf(title, sizeof(title), "%s%d", "CY", info.code);
        strcat(info.title, title);
        strcat(info.text, textYAxisHomingAbnormality[language]);
        info.level = 2;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 2581:
        snprintf(title, sizeof(title), "%s%d", "CZ", info.code);
        strcat(info.title, title);
        strcat(info.text, textZAxisHomingAbnormality[language]);
        info.level = 2;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 2585:
        snprintf(title, sizeof(title), "%s%d", "CX", info.code);
        strcat(info.title, title);
        strcat(info.text, textXAxisPrintCoordinatesOutOf[language]);
        info.level = 2;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 2586:
        snprintf(title, sizeof(title), "%s%d", "CY", info.code);
        strcat(info.title, title);
        strcat(info.text, textYAxisPrintCoordinatesOutOf[language]);
        info.level = 2;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 2587:
        snprintf(title, sizeof(title), "%s%d", "CZ", info.code);
        strcat(info.title, title);
        strcat(info.text, textZAxisPrintCoordinatesOutOf[language]);
        info.level = 2;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 2588:
        snprintf(title, sizeof(title), "%s%d", "CZ", info.code);
        strcat(info.title, title);
        strcat(info.text, textZOffsetExceedsLimit[language]);
        info.level = 2;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 2710:
        snprintf(title, sizeof(title), "%s%04d", "CA", info.code);
        strcat(info.title, title);
        strcat(info.text, textBeltTensionModuleAbnormal[language]);
        info.level = 1;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2711:
        snprintf(title, sizeof(title), "%s%04d", "CA", info.code);
        strcat(info.title, title);
        strcat(info.text, textAutoBeltTensionFailure[language]);
        info.level = 1;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2712:
        snprintf(title, sizeof(title), "%s%04d", "CA", info.code);
        strcat(info.title, title);
        strcat(info.text, textBeltTensionModuleErrorRightSide_1[language]);
        info.level = 1;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2713:
        snprintf(title, sizeof(title), "%s%04d", "CA", info.code);
        strcat(info.title, title);
        strcat(info.text, textBeltTensionModuleErrorLeftSide_1[language]);
        info.level = 1;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2714:
        snprintf(title, sizeof(title), "%s%04d", "CA", info.code);
        strcat(info.title, title);
        strcat(info.text, textBeltTensionModuleErrorRightSide_2[language]);
        info.level = 1;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2715:
        snprintf(title, sizeof(title), "%s%04d", "CA", info.code);
        strcat(info.title, title);
        strcat(info.text, textBeltTensionModuleErrorLeftSide_2[language]);
        info.level = 1;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2716:
        snprintf(title, sizeof(title), "%s%04d", "CA", info.code);
        strcat(info.title, title);
        strcat(info.text, textBeltTensionModuleErrorPleaseTroubleshoot_1[language]);
        info.level = 1;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2717:
        snprintf(title, sizeof(title), "%s%04d", "CA", info.code);
        strcat(info.title, title);
        strcat(info.text, textBeltTensionModuleErrorPleaseTroubleshoot_2[language]);
        info.level = 1;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2718:
        snprintf(title, sizeof(title), "%s%04d", "CA", info.code);
        strcat(info.title, title);
        strcat(info.text, textBeltTensionTimeoutFailurePleaseTry_1[language]);
        info.level = 1;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2719:
        snprintf(title, sizeof(title), "%s%04d", "CA", info.code);
        strcat(info.title, title);
        strcat(info.text, textBeltTensionTimeoutFailurePleaseTry_2[language]);
        info.level = 1;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2720:
        snprintf(title, sizeof(title), "%s%04d", "CA", info.code);
        strcat(info.title, title);
        strcat(info.text, textAbnormalBeltTensioningModuleRightBelt[language]);
        info.level = 1;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2721:
        snprintf(title, sizeof(title), "%s%04d", "CA", info.code);
        strcat(info.title, title);
        strcat(info.text, textAbnormalBeltTensioningModuleLeftBelt[language]);
        info.level = 1;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2761:
        snprintf(title, sizeof(title), "%s%04d", "TE", info.code);
        strcat(info.title, title);
        strcat(info.text, textUnableToReadNozzleLevelingSensor[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2762:
        snprintf(title, sizeof(title), "%s%04d", "TE", info.code);
        strcat(info.title, title);
        strcat(info.text, textTheExtruderLevelingSensorMayBe[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2766:
        snprintf(title, sizeof(title), "%s%04d", "TE", info.code);
        strcat(info.title, title);
        strcat(info.text, textFailedToReturnToXYAxes[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2768:
        snprintf(title, sizeof(title), "%s%04d", "CZ", info.code);
        strcat(info.title, title);
        strcat(info.text, textZAxisHomingIssueMayHave[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2783:
    case 2784:
    case 2785:
    case 2789:
        if (strcmp(motor, "z1") == 0 || strcmp(motor, "z2") == 0 || strcmp(motor, "z") == 0) {
            snprintf(info.text, sizeof(info.text), textAbnormalResistanceUnderTheHotbedMotor[language], motor);
        } else if (strcmp(motor, "x") == 0 || strcmp(motor, "y") == 0) {
            snprintf(info.text, sizeof(info.text), textAbnormalResistanceInTheAxisMovement[language], motor);
        } else if (strcmp(motor, "e") == 0) {
            snprintf(info.text, sizeof(info.text), "%s", textExtruderExtrusionAnomalyPossibleClogOr[language]);
        }
        snprintf(title, sizeof(title), "%s%04d-%s", "CM", info.code, motor);
        strcat(info.title, title);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        if (!IsPrintIdle() && strcmp(motor, "e") == 0) {
            strcat(info.buttons[1], textRetry[language]);
        }
        break;
    case 2781:
    case 2786:
        if (strcmp(motor, "z1") == 0 || strcmp(motor, "z2") == 0 || strcmp(motor, "z") == 0) {
            if (!IsPrintIdle()) {
                snprintf(info.text, sizeof(info.text), "%s", textZMotorZMotorSpeedLimit_2[language]);
            } else {
                snprintf(info.text, sizeof(info.text), "%s", textZMotorZMotorSpeedLimit_1[language]);
            }
        } else if (strcmp(motor, "x") == 0 || strcmp(motor, "y") == 0) {
            if (!IsPrintIdle()) {
                snprintf(info.text, sizeof(info.text), "%s", textXYMotorXYMotorSpeedLimit_2[language]);
            } else {
                snprintf(info.text, sizeof(info.text), "%s", textXYMotorXYMotorSpeedLimit_1[language]);
            }
        } else if (strcmp(motor, "e") == 0) {
            if (!IsPrintIdle()) {
                snprintf(info.text, sizeof(info.text), "%s", textEMotorExtruderSpeedLimitExceeded_2[language]);
            } else {
                snprintf(info.text, sizeof(info.text), "%s", textEMotorExtruderSpeedLimitExceeded_1[language]);
            }
        }
        snprintf(title, sizeof(title), "%s%04d-%s", "CM", info.code, motor);
        strcat(info.title, title);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2782:
    case 2787:
    case 2788:
        if (strcmp(motor, "z1") == 0 || strcmp(motor, "z2") == 0 || strcmp(motor, "z") == 0) {
            snprintf(info.text, sizeof(info.text), textStepServoHardwareAbnormalPrintPlate[language], motor);
        } else {
            snprintf(info.text, sizeof(info.text), textStepServoHardwareAbnormalPleaseTry[language], motor);
        }
        snprintf(title, sizeof(title), "%s%04d-%s", "CM", info.code, motor);
        strcat(info.title, title);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2790:
    case 2791:
    case 2792:
    case 2793:
    case 2794:
        snprintf(title, sizeof(title), "%s%04d-%s", "CM", info.code, motor);
        strcat(info.title, title);
        snprintf(info.text, sizeof(info.text), textMotorMotorIdentificationErrorDetectedThe[language], motor, motor);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2797:
        snprintf(title, sizeof(title), "%s%04d", "BM", info.code);
        strcat(info.title, title);
        snprintf(info.text, sizeof(info.text), "%s", textExtruderMCUTemperatureIsTooHigh[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2798:
    case 2799:
    case 2800:
    case 2801:
    case 2802:
        snprintf(title, sizeof(title), "%s%04d-%s", "CM", info.code, motor);
        strcat(info.title, title);
        snprintf(info.text, sizeof(info.text), textAxisStepServoMotorInitializationError[language], motor);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2000:
    case 2001:
    case 2060:
    case 2092:
    case 2093:
    case 2094:
    case 2294:
    case 2353:
    case 3000:
    case 3001:
    case 3002:
        snprintf(title, sizeof(title), "%s%d", "XS", info.code);
        strcat(info.title, title);
        strcat(info.text, textSystemErrorTryRestarting[language]);
        info.level = 2;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 2505:
        strcat(info.title, textError_1[language]);
        strcat(info.text, textMotorDriveException[language]);
        AddButtons(&info, isSetup, isPrinting);
        info.level = 2;
        break;
    case 2211:
        strcat(info.title, textError_1[language]);
        strcat(info.text, textPrintTaskPaused[language]);
        AddButtons(&info, isSetup, isPrinting);
        info.level = 0;
        break;
    case 2298:
        snprintf(title, sizeof(title), "%s%04d", "BM", info.code);
        strcat(info.title, title);
        snprintf(info.text, sizeof(info.text), "%s", textCanNotUpdateMCU0Config[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2831:
    case 2839:
    case 2843:
    case 2848: {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:5296", "cfs box error %d, error msg : %p", code, text);
        if (text == NULL) {
            info.isKnown = false;
            break;
        }
        struct json_object *root = json_tokener_parse(text);
        if (root != NULL) {
            struct json_object *item = json_object_array_get_idx(root, 0);
            int box = json_object_get_int64(item);
            if (info.code == 2831) {
                snprintf(title, sizeof(title), "%s%04d", "FS", info.code);
                strcat(info.title, title);
                snprintf(info.text, sizeof(info.text), textNoCommunicationIssuePleaseTryAgain[language], box);
                info.level = 2;
                strcat(info.buttons[0], textOK_3[language]);
                json_object_put(root);
                break;
            }
            struct json_object *item2 = json_object_array_get_idx(root, 1);
            const char *slot = json_object_get_string(item2);
            if (info.code == 2839) {
                snprintf(title, sizeof(title), "%s%04d", "FR", info.code);
                strcat(info.title, title);
                snprintf(info.text, sizeof(info.text), textFilamentRunsOutPleaseRefill[language], box, slot);
                info.level = 2;
                strcat(info.buttons[0], textOK_3[language]);
                strcat(info.buttons[1], textRetry[language]);
                info.isKnown = false;
            } else if (info.code == 2843) {
                snprintf(title, sizeof(title), "%s%04d", "FS", info.code);
                strcat(info.title, title);
                snprintf(info.text, sizeof(info.text), textRFIDCannotBeReadPleaseManually[language], box, slot);
                info.level = 1;
                strcat(info.buttons[0], textOK_3[language]);
            } else if (info.code == 2848) {
                snprintf(title, sizeof(title), "%s%04d", "FR", info.code);
                strcat(info.title, title);
                snprintf(info.text, sizeof(info.text), textFilamentMayBeBrokenInCFS[language], box, slot);
                info.level = 2;
                strcat(info.buttons[0], textOK_3[language]);
                strcat(info.buttons[1], textRetry[language]);
            }
        } else {
            info.isKnown = false;
        }
        json_object_put(root);
        break;
    }
    case 2832:
        snprintf(title, sizeof(title), "%s%04d", "FR", info.code);
        strcat(info.title, title);
        strcpy(info.text, textRetractIssueCheckForFilamentOr[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        strcat(info.buttons[1], textRetry[language]);
        break;
    case 2833:
        snprintf(title, sizeof(title), "%s%04d", "FR", info.code);
        strcat(info.title, title);
        strcpy(info.text, textFeedIssueCheckForFilamentOr[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        strcat(info.buttons[1], textRetry[language]);
        break;
    case 2834:
        snprintf(title, sizeof(title), "%s%04d", "FS", info.code);
        strcat(info.title, title);
        strcpy(info.text, textCFSSystemError[language]);
        info.level = 1;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2835:
        snprintf(title, sizeof(title), "%s%04d", "FR", info.code);
        strcat(info.title, title);
        strcpy(info.text, textFeedIssueFilamentMayBeStuck_1[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        strcat(info.buttons[1], textRetry[language]);
        break;
    case 2836:
        snprintf(title, sizeof(title), "%s%04d", "FR", info.code);
        strcat(info.title, title);
        strcpy(info.text, textFeedIssueFilamentMayBeBlocked[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        strcat(info.buttons[1], textRetry[language]);
        break;
    case 2837:
        snprintf(title, sizeof(title), "%s%04d", "FO", info.code);
        strcat(info.title, title);
        strcpy(info.text, textFeedIssueFilamentMayBeJammed[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        strcat(info.buttons[1], textRetry[language]);
        break;
    case 2838:
        snprintf(title, sizeof(title), "%s%04d", "FO", info.code);
        strcat(info.title, title);
        strcpy(info.text, textFeedIssueFilamentMayBeStuck_2[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        strcat(info.buttons[1], textRetry[language]);
        break;
    case 2840:
        snprintf(title, sizeof(title), "%s%04d", "FS", info.code);
        strcat(info.title, title);
        strcpy(info.text, textCommandFailedCurrentScenarioDoesNot[language]);
        info.level = 1;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2841:
        snprintf(title, sizeof(title), "%s%04d", "TC", info.code);
        strcat(info.title, title);
        strcpy(info.text, textCutterIssueCutterMightBeJammed[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        strcat(info.buttons[1], textRetry[language]);
        break;
    case 2844:
        snprintf(title, sizeof(title), "%s%04d", "FB", info.code);
        strcat(info.title, title);
        strcpy(info.text, textPTFETubeMayHaveDetachedFrom[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        strcat(info.buttons[1], textRetry[language]);
        break;
    case 2845:
        snprintf(title, sizeof(title), "%s%04d", "FO", info.code);
        strcat(info.title, title);
        strcpy(info.text, textExtruderMayBeCloggedClickRetry[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        strcat(info.buttons[1], textRetry[language]);
        break;
    case 2846:
        snprintf(title, sizeof(title), "%s%04d", "FB", info.code);
        strcat(info.title, title);
        strcpy(info.text, textTheFilamentBufferSignalIsAbnormal[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        strcat(info.buttons[1], textRetry[language]);
        break;
    case 2847:
        snprintf(title, sizeof(title), "%s%04d", "FB", info.code);
        strcat(info.title, title);
        strcpy(info.text, textFilamentMayTangledPleaseTryAgain[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        strcat(info.buttons[1], textRetry[language]);
        break;
    case 2849:
        snprintf(title, sizeof(title), "%s%04d", "FR", info.code);
        strcat(info.title, title);
        strcpy(info.text, textRetractIssueFilamentCannotBeReturned[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        strcat(info.buttons[1], textRetry[language]);
        break;
    case 2850:
        snprintf(title, sizeof(title), "%s%04d", "FR", info.code);
        strcat(info.title, title);
        strcpy(info.text, textRetractIssueOtherFilamentsMayBe[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        strcat(info.buttons[1], textRetry[language]);
        break;
    case 2851:
        snprintf(title, sizeof(title), "%s%04d", "FR", info.code);
        strcat(info.title, title);
        strcpy(info.text, textRetractIssueFilamentBufferFailurePlease[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        strcat(info.buttons[1], textRetry[language]);
        break;
    case 2852:
        snprintf(title, sizeof(title), "%s%04d", "TR", info.code);
        strcat(info.title, title);
        strcat(info.text, textFilamentDetectorTriggeredAbnormallyFilamentMay[language]);
        info.level = 1;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2853:
        snprintf(title, sizeof(title), "%s%04d", "FH", info.code);
        strcat(info.title, title);
        strcat(info.text, textCFSTemperatureAndHumiditySensorAbnormal[language]);
        info.level = 1;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2854:
        snprintf(title, sizeof(title), "%s%04d", "TC", info.code);
        strcat(info.title, title);
        strcat(info.text, textFilamentDetectedInTheExtruderAffecting[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2855:
        snprintf(title, sizeof(title), "%s%04d", "TC", info.code);
        strcat(info.title, title);
        strcat(info.text, textCutterCalibratFailedPleaseTryAgain[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2856:
        snprintf(title, sizeof(title), "%s%04d", "TC", info.code);
        strcat(info.title, title);
        strcat(info.text, textCutterIssueTheCutterMayBe[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        strcat(info.buttons[1], textRetry[language]);
        break;
    case 2857:
        snprintf(title, sizeof(title), "%s%04d", "FM", info.code);
        strcat(info.title, title);
        strcat(info.text, textCFSFeedingMotorOverloadMaybeExcessive[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        strcat(info.buttons[1], textRetry[language]);
        break;
    case 2858:
        snprintf(title, sizeof(title), "%s%04d", "FS", info.code);
        strcat(info.title, title);
        strcat(info.text, textCFSEEPROMAbnormal[language]);
        info.level = 1;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2859:
        snprintf(title, sizeof(title), "%s%04d", "FO", info.code);
        strcat(info.title, title);
        strcat(info.text, textCFSFilamentOdometryAbnormal[language]);
        info.level = 1;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2860:
        snprintf(title, sizeof(title), "%s%04d", "FB", info.code);
        strcat(info.title, title);
        strcat(info.text, textCFSFilamentBufferAbnormal[language]);
        info.level = 1;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2861:
        snprintf(title, sizeof(title), "%s%04d", "FS", info.code);
        strcat(info.title, title);
        strcat(info.text, textCFSLeftRFIDBoardAbnormal[language]);
        info.level = 1;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2862:
        snprintf(title, sizeof(title), "%s%04d", "FS", info.code);
        strcat(info.title, title);
        strcat(info.text, textCFSRightRFIDBoardAbnormal[language]);
        info.level = 1;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2863:
        snprintf(title, sizeof(title), "%s%04d", "TR", info.code);
        strcat(info.title, title);
        strcpy(info.text, textRetractIssueExtruderFilamentSensorAnomaly[language]);
        info.level = 2;
        AddButtons(&info, isSetup, isPrinting);
        break;
    case 2864:
        snprintf(title, sizeof(title), "%s%04d", "FB", info.code);
        strcat(info.title, title);
        strcpy(info.text, textFeedIssueFilamentBufferFailurePlease[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        strcat(info.buttons[1], textRetry[language]);
        break;
    case 2865:
        snprintf(title, sizeof(title), "%s%04d", "FR", info.code);
        strcat(info.title, title);
        strcpy(info.text, textFeedIssueFilamentFailedToExit[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        strcat(info.buttons[1], textRetry[language]);
        break;
    case 2866:
        snprintf(title, sizeof(title), "%s%04d", "TC", info.code);
        strcat(info.title, title);
        strcpy(info.text, textCutterNotDetected[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    case 2870: {
        if (text == NULL) {
            break;
        }
        struct json_object *root = json_tokener_parse(text);
        if (root != NULL) {
            struct json_object *box = json_object_array_get_idx(root, 0);
            int boxId __attribute__((unused)) = json_object_get_int(box);
            struct json_object *side = json_object_array_get_idx(root, 1);
            bool isLeft = strcmp(json_object_get_string(side), "L") == 0;
            struct json_object *mode = json_object_array_get_idx(root, 2);
            bool isAuto = strcmp(json_object_get_string(mode), "AUTO") == 0;
            snprintf(title, sizeof(title), "%s%04d", "FT", info.code);
            strcat(info.title, title);
            snprintf(info.text, sizeof(info.text), textAbnormalHeatingInTheChamberStopped[language],
                     isLeft ? textL[language] : textR[language],
                     isAuto ? textAutoDehumidifying[language] : textActiveDrying[language]);
            info.level = 2;
            strcat(info.buttons[0], textOK_3[language]);
        }
        break;
    }
    case 2871: {
        if (text == NULL) {
            break;
        }
        struct json_object *root = json_tokener_parse(text);
        if (root != NULL) {
            struct json_object *box = json_object_array_get_idx(root, 0);
            int boxId __attribute__((unused)) = json_object_get_int(box);
            struct json_object *side = json_object_array_get_idx(root, 1);
            bool isLeft = strcmp(json_object_get_string(side), "L") == 0;
            struct json_object *mode = json_object_array_get_idx(root, 2);
            bool isAuto = strcmp(json_object_get_string(mode), "AUTO") == 0;
            snprintf(title, sizeof(title), "%s%04d", "FT", info.code);
            strcat(info.title, title);
            snprintf(info.text, sizeof(info.text), textHeatingTemperatureAboveTheMaximumIn[language],
                     isLeft ? textL[language] : textR[language],
                     isAuto ? textAutoDehumidifying[language] : textActiveDrying[language]);
            info.level = 2;
            strcat(info.buttons[0], textOK_3[language]);
        }
        break;
    }
    case 2872: {
        if (text == NULL) {
            break;
        }
        struct json_object *root = json_tokener_parse(text);
        if (root != NULL) {
            struct json_object *box = json_object_array_get_idx(root, 0);
            int boxId __attribute__((unused)) = json_object_get_int(box);
            struct json_object *side = json_object_array_get_idx(root, 1);
            bool isLeft = strcmp(json_object_get_string(side), "L") == 0;
            struct json_object *mode = json_object_array_get_idx(root, 2);
            bool isAuto = strcmp(json_object_get_string(mode), "AUTO") == 0;
            snprintf(title, sizeof(title), "%s%04d", "FP", info.code);
            strcat(info.title, title);
            snprintf(info.text, sizeof(info.text), textChamberFanFaultStoppedPleaseCheck[language],
                     isLeft ? textL[language] : textR[language],
                     isAuto ? textAutoDehumidifying[language] : textActiveDrying[language]);
            info.level = 2;
            strcat(info.buttons[0], textOK_3[language]);
        }
        break;
    }
    case 2873: {
        if (text == NULL) {
            break;
        }
        struct json_object *root = json_tokener_parse(text);
        if (root != NULL) {
            struct json_object *box = json_object_array_get_idx(root, 0);
            int boxId __attribute__((unused)) = json_object_get_int(box);
            struct json_object *side = json_object_array_get_idx(root, 1);
            bool isLeft = strcmp(json_object_get_string(side), "L") == 0;
            struct json_object *mode = json_object_array_get_idx(root, 2);
            bool isAuto = strcmp(json_object_get_string(mode), "AUTO") == 0;
            snprintf(title, sizeof(title), "%s%04d", "FT", info.code);
            strcat(info.title, title);
            snprintf(info.text, sizeof(info.text), textTemperatureSensorFaultInTheChamber[language],
                     isLeft ? textL[language] : textR[language],
                     isAuto ? textAutoDehumidifying[language] : textActiveDrying[language]);
            info.level = 2;
            strcat(info.buttons[0], textOK_3[language]);
        }
        break;
    }
    case 2874: {
        if (text == NULL) {
            break;
        }
        struct json_object *root = json_tokener_parse(text);
        if (root != NULL) {
            struct json_object *box = json_object_array_get_idx(root, 0);
            int boxId __attribute__((unused)) = json_object_get_int(box);
            struct json_object *side = json_object_array_get_idx(root, 1);
            bool isLeft = strcmp(json_object_get_string(side), "L") == 0;
            struct json_object *mode = json_object_array_get_idx(root, 2);
            bool isAuto = strcmp(json_object_get_string(mode), "AUTO") == 0;
            snprintf(title, sizeof(title), "%s%04d", "FF", info.code);
            strcat(info.title, title);
            snprintf(info.text, sizeof(info.text), textChamberFanFaultIsStoppedPlease[language],
                     isLeft ? textL[language] : textR[language],
                     isAuto ? textAutoDehumidifying[language] : textActiveDrying[language]);
            info.level = 2;
            strcat(info.buttons[0], textOK_3[language]);
        }
        break;
    }
    case 2875:
        snprintf(title, sizeof(title), "%s%04d", "FV", info.code);
        strcat(info.title, title);
        strcpy(info.text, textIndependentDryingPowerDisconnectedPleaseCheck[language]);
        info.level = 2;
        strcat(info.buttons[0], textOK_3[language]);
        break;
    default:
        if (info.code == 2061) {
            info.isKnown = false;
        }
        snprintf(title, sizeof(title), "%04d", info.code);
        strcat(info.title, title);
        strcat(info.text, textUnknownException[language]);
        info.level = 1;
        AddButtons(&info, isSetup, isPrinting);
        break;
    }
    return info;
}
#pragma GCC diagnostic pop

int GetFaultName(char *name, int size, int code, bool withCode)
{
    if (name == NULL || size <= 6) {
        return -1;
    }
    if (code <= 0) {
        return -1;
    }
    int ret = 0;
    switch (code) {
    case 100:
    case 102:
        snprintf(name, size, "%s%04d", "XD", code);
        break;
    case 101:
        snprintf(name, size, "%s%04d", "AC", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 103:
        snprintf(name, size, "%s%04d", "AC", code);
        break;
    case 104:
        snprintf(name, size, "%s%04d", "AC", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 109:
        snprintf(name, size, "%s%04d", "CF", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 110:
        snprintf(name, size, "%s%04d", "BM", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 111:
        snprintf(name, size, "%s%04d", "BM", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 112:
        snprintf(name, size, "%s%04d", "BM", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 114:
        snprintf(name, size, "%s%04d", "XD", code);
        break;
    case 115:
        snprintf(name, size, "%s%04d", "CM", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 116:
        snprintf(name, size, "%s%04d", "TR", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 117:
        snprintf(name, size, "%s%04d", "AC", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 119:
        snprintf(name, size, "%s%04d", "AC", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 120:
        snprintf(name, size, "%s%04d", "CA", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 121:
        snprintf(name, size, "%s%04d", "FR", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 122:
        snprintf(name, size, "%s%04d", "FR", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 123:
        snprintf(name, size, "%s%04d", "AC", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 124:
        snprintf(name, size, "%s%04d", "AC", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 125:
        snprintf(name, size, "%s%04d", "XD", code);
        break;
    case 126:
        snprintf(name, size, "%s%04d", "FS", code);
        break;
    case 500:
        snprintf(name, size, "%s%04d", "AC", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 501:
        snprintf(name, size, "%s%04d", "TF", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 502:
        snprintf(name, size, "%s%04d", "CF", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 503:
        snprintf(name, size, "%s%04d", "AC", code);
        break;
    case 504:
        snprintf(name, size, "%s%04d", "AC", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 505:
        snprintf(name, size, "%s%04d", "AL", code);
        break;
    case 506:
        snprintf(name, size, "%s%04d", "AL", code);
        break;
    case 507:
        snprintf(name, size, "%s%04d", "AL", code);
        break;
    case 113:
    case 508:
        snprintf(name, size, "%s%04d", "BS", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 509:
        snprintf(name, size, "%s%04d", "AC", code);
        break;
    case 510:
        snprintf(name, size, "%s%04d", "AC", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 511:
        snprintf(name, size, "%s%04d", "AC", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 512:
        snprintf(name, size, "%s%04d", "AC", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 513:
        snprintf(name, size, "%s%04d", "AC", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 514:
        snprintf(name, size, "%s%04d", "AC", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 515:
        snprintf(name, size, "%s%04d", "AC", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 516:
        snprintf(name, size, "%s%04d", "AC", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 517:
        snprintf(name, size, "%s%04d", "AC", code);
        break;
    case 521:
        snprintf(name, size, "%s%04d", "AC", code);
        break;
    case 523:
        snprintf(name, size, "%s%04d", "AC", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 526:
        snprintf(name, size, "%s%04d", "TF", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 527:
        snprintf(name, size, "%s%04d", "AC", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 528:
        snprintf(name, size, "%s%04d", "FO", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 529:
        snprintf(name, size, "%s%04d", "AC", code);
        break;
    case 530:
        snprintf(name, size, "%s%04d", "CL", code);
        break;
    case 2022:
    case 2023:
        snprintf(name, size, "%04d", code);
        break;
    case 2095:
        snprintf(name, size, "%s%d", "CX", code);
        break;
    case 2111:
        snprintf(name, size, "%s%d", "TE", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2352:
        snprintf(name, size, "%s%d", "CZ", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2355:
        snprintf(name, size, "%s%d", "BM", code);
        break;
    case 2357:
        snprintf(name, size, "%s%d", "CL", code);
        break;
    case 2509:
        snprintf(name, size, "%s%d", "TE", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2510:
        snprintf(name, size, "%s%d", "CB", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2511:
        snprintf(name, size, "%s%d", "CT", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2512:
        snprintf(name, size, "%s%d", "BM", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2515:
        snprintf(name, size, "%s%d", "TE", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2516:
        snprintf(name, size, "%s%d", "CB", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2517:
        snprintf(name, size, "%s%d", "CT", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2519:
        snprintf(name, size, "%s%d", "CP", code);
        break;
    case 2521:
    case 2522:
    case 2532:
    case 2536:
        snprintf(name, size, "%s%d", "CL", 2536);
        if (withCode) {
            ret = code;
        }
        break;
    case 2520:
    case 2523:
    case 2524:
    case 2526:
    case 2527:
    case 2529:
    case 2533:
    case 2537:
        snprintf(name, size, "%s%d", "CL", 2537);
        if (withCode) {
            ret = code;
        }
        break;
    case 2351:
        snprintf(name, size, "%s%d", "CZ", code);
        break;
    case 2455:
        snprintf(name, size, "%s%d", "XD", 2455);
        break;
    case 2559:
        snprintf(name, size, "%s%d", "CP", code);
        break;
    case 2562:
        snprintf(name, size, "%s%d", "CB", code);
        break;
    case 2564:
        snprintf(name, size, "%s%d", "TE", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2565:
        snprintf(name, size, "%s%d", "CB", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2566:
        snprintf(name, size, "%s%d", "CX", code);
        break;
    case 2567:
        snprintf(name, size, "%s%d", "CY", code);
        break;
    case 2568:
        snprintf(name, size, "%s%d", "CZ", code);
        break;
    case 2571:
        snprintf(name, size, "%s%d", "XD", code);
        break;
    case 2573:
        snprintf(name, size, "%s%d", "CX", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2577:
        snprintf(name, size, "%s%d", "CY", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2581:
        snprintf(name, size, "%s%d", "CZ", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2585:
        snprintf(name, size, "%s%d", "CX", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2586:
        snprintf(name, size, "%s%d", "CY", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2587:
        snprintf(name, size, "%s%d", "CZ", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2588:
        snprintf(name, size, "%s%d", "CZ", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2710:
        snprintf(name, size, "%s%04d", "CA", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2711:
        snprintf(name, size, "%s%04d", "CA", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2712:
        snprintf(name, size, "%s%04d", "CA", code);
        break;
    case 2713:
        snprintf(name, size, "%s%04d", "CA", code);
        break;
    case 2714:
        snprintf(name, size, "%s%04d", "CA", code);
        break;
    case 2715:
        snprintf(name, size, "%s%04d", "CA", code);
        break;
    case 2716:
        snprintf(name, size, "%s%04d", "CA", code);
        break;
    case 2717:
        snprintf(name, size, "%s%04d", "CA", code);
        break;
    case 2718:
        snprintf(name, size, "%s%04d", "CA", code);
        break;
    case 2719:
        snprintf(name, size, "%s%04d", "CA", code);
        break;
    case 2720:
        snprintf(name, size, "%s%04d", "CA", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2721:
        snprintf(name, size, "%s%04d", "CA", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2761:
        snprintf(name, size, "%s%04d", "TE", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2762:
        snprintf(name, size, "%s%04d", "TE", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2766:
        snprintf(name, size, "%s%04d", "TE", code);
        break;
    case 2768:
        snprintf(name, size, "%s%04d", "CZ", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2783:
    case 2784:
    case 2785:
    case 2789:
        snprintf(name, size, "%s%04d", "CM", code);
        break;
    case 2781:
    case 2786:
        snprintf(name, size, "%s%04d", "CM", code);
        break;
    case 2782:
    case 2787:
    case 2788:
        snprintf(name, size, "%s%04d", "CM", 2782);
        if (withCode) {
            ret = code;
        }
        break;
    case 2790:
    case 2791:
    case 2792:
    case 2793:
    case 2794:
        snprintf(name, size, "%s%04d", "CM", 2790);
        if (withCode) {
            ret = code;
        }
        break;
    case 2797:
        snprintf(name, size, "%s%04d", "BM", code);
        break;
    case 2798:
    case 2799:
    case 2800:
    case 2801:
    case 2802:
        snprintf(name, size, "%s%04d", "CM", 2798);
        if (withCode) {
            ret = code;
        }
        break;
    case 2000:
    case 2001:
    case 2060:
    case 2093:
    case 3000:
    case 3001:
    case 3002:
        snprintf(name, size, "%s%d", "XS", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2092:
    case 2094:
    case 2294:
    case 2353:
        snprintf(name, size, "%s%d", "XS", code);
        break;
    case 2505:
        snprintf(name, size, "%04d", code);
        break;
    case 2211:
        snprintf(name, size, "%04d", code);
        break;
    case 2298:
        snprintf(name, size, "%s%04d", "BM", code);
        break;
    case 2831:
        snprintf(name, size, "%s%04d", "FS", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2839:
        snprintf(name, size, "%s%04d", "FR", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2843:
        snprintf(name, size, "%s%04d", "FS", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2848:
        snprintf(name, size, "%s%04d", "FR", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2832:
        snprintf(name, size, "%s%04d", "FR", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2833:
        snprintf(name, size, "%s%04d", "FR", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2834:
        snprintf(name, size, "%s%04d", "FS", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2835:
        snprintf(name, size, "%s%04d", "FR", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2836:
        snprintf(name, size, "%s%04d", "FR", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2837:
        snprintf(name, size, "%s%04d", "FO", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2838:
        snprintf(name, size, "%s%04d", "FO", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2840:
        snprintf(name, size, "%s%04d", "FS", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2841:
        snprintf(name, size, "%s%04d", "TC", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2844:
        snprintf(name, size, "%s%04d", "FB", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2845:
        snprintf(name, size, "%s%04d", "FO", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2846:
        snprintf(name, size, "%s%04d", "FB", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2847:
        snprintf(name, size, "%s%04d", "FB", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2849:
        snprintf(name, size, "%s%04d", "FR", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2850:
        snprintf(name, size, "%s%04d", "FR", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2851:
        snprintf(name, size, "%s%04d", "FR", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2852:
        snprintf(name, size, "%s%04d", "TR", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2853:
        snprintf(name, size, "%s%04d", "FH", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2854:
        snprintf(name, size, "%s%04d", "TC", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2855:
        snprintf(name, size, "%s%04d", "TC", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2856:
        snprintf(name, size, "%s%04d", "TC", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2857:
        snprintf(name, size, "%s%04d", "FM", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2858:
        snprintf(name, size, "%s%04d", "FS", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2859:
        snprintf(name, size, "%s%04d", "FO", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2860:
        snprintf(name, size, "%s%04d", "FB", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2861:
        snprintf(name, size, "%s%04d", "FS", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2862:
        snprintf(name, size, "%s%04d", "FS", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2863:
        snprintf(name, size, "%s%04d", "TR", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2864:
        snprintf(name, size, "%s%04d", "FB", code);
        if (withCode) {
            ret = code;
        }
        break;
    case 2865:
        snprintf(name, size, "%s%04d", "FR", code);
        break;
    case 2866:
        snprintf(name, size, "%s%04d", "TC", code);
        break;
    case 2870:
        snprintf(name, size, "%s%04d", "FT", code);
        break;
    case 2871:
        snprintf(name, size, "%s%04d", "FT", code);
        break;
    case 2872:
        snprintf(name, size, "%s%04d", "FP", code);
        break;
    case 2873:
        snprintf(name, size, "%s%04d", "FT", code);
        break;
    case 2874:
        snprintf(name, size, "%s%04d", "FF", code);
        break;
    case 2875:
        snprintf(name, size, "%s%04d", "FV", code);
        break;
    default:
        snprintf(name, size, "%04d", code);
        break;
    }
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Widgets.c:7034", "error use for url: %d, code %d, res %d", withCode, code,
             ret);
    return ret;
}

int CountOpenErrors(void)
{
    return openErrors;
}

int GetFaultLevel(int code)
{
    int ret = 1;
    if (code == 0) {
        return ret;
    }
    switch (code) {
    case 115:
    case 116:
        ret = 3;
        break;
    case 2211:
        ret = 0;
        break;
    case 100:
    case 102:
    case 110:
    case 111:
    case 112:
    case 113:
    case 500:
    case 501:
    case 502:
    case 504:
    case 505:
    case 506:
    case 507:
    case 508:
    case 509:
    case 510:
    case 511:
    case 512:
    case 513:
    case 514:
    case 515:
    case 516:
    case 517:
    case 521:
    case 523:
    case 526:
    case 527:
    case 528:
    case 529:
    case 530:
    case 2095:
    case 2511:
    case 2517:
    case 2519:
    case 2559:
    case 2562:
    case 2710:
    case 2711:
    case 2712:
    case 2713:
    case 2714:
    case 2715:
    case 2716:
    case 2717:
    case 2718:
    case 2719:
    case 2720:
    case 2721:
    case 2834:
    case 2840:
    case 2843:
    case 2852:
    case 2853:
    case 2858:
    case 2859:
    case 2860:
    case 2861:
    case 2862:
        ret = 1;
        break;
    case 101:
    case 103:
    case 104:
    case 109:
    case 114:
    case 117:
    case 119:
    case 120:
    case 121:
    case 122:
    case 123:
    case 124:
    case 125:
    case 126:
    case 503:
    case 2000:
    case 2001:
    case 2022:
    case 2023:
    case 2060:
    case 2092:
    case 2093:
    case 2094:
    case 2111:
    case 2294:
    case 2298:
    case 2351:
    case 2352:
    case 2353:
    case 2355:
    case 2357:
    case 2455:
    case 2505:
    case 2509:
    case 2510:
    case 2512:
    case 2515:
    case 2516:
    case 2520:
    case 2521:
    case 2522:
    case 2523:
    case 2524:
    case 2526:
    case 2527:
    case 2529:
    case 2532:
    case 2533:
    case 2536:
    case 2537:
    case 2564:
    case 2565:
    case 2566:
    case 2567:
    case 2568:
    case 2571:
    case 2573:
    case 2577:
    case 2581:
    case 2585:
    case 2586:
    case 2587:
    case 2588:
    case 2761:
    case 2762:
    case 2766:
    case 2768:
    case 2781:
    case 2782:
    case 2783:
    case 2784:
    case 2785:
    case 2786:
    case 2787:
    case 2788:
    case 2789:
    case 2790:
    case 2791:
    case 2792:
    case 2793:
    case 2794:
    case 2797:
    case 2798:
    case 2799:
    case 2800:
    case 2801:
    case 2802:
    case 2831:
    case 2832:
    case 2833:
    case 2835:
    case 2836:
    case 2837:
    case 2838:
    case 2839:
    case 2841:
    case 2844:
    case 2845:
    case 2846:
    case 2847:
    case 2848:
    case 2849:
    case 2850:
    case 2851:
    case 2854:
    case 2855:
    case 2856:
    case 2857:
    case 2863:
    case 2864:
    case 2865:
    case 2866:
    case 2870:
    case 2871:
    case 2872:
    case 2873:
    case 2874:
    case 2875:
    case 3000:
    case 3001:
    case 3002:
        ret = 2;
        break;
    default:
        ret = 1;
        break;
    }
    return ret;
}
