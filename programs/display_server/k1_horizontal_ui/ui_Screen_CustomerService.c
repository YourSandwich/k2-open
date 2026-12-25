/* Support, error history, logs and maintenance. The log goes to a USB stick or, on request, to Creality.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_CustomerService.c (0x65710-0x7128c), 1:1 reference. GPLv3. */
#include "ui_Screen_CustomerService.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#include <json-c/json.h>

#include "commu_thread.h"
#include "custom.h"
#include "FileManager.h"
#include "language.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "multiColor.h"
#include "mystyle.h"
#include "return_nothing.h"
#include "SaveFile.h"
#include "ServerMessage.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_Screen_Exportlog.h"
#include "ui_screen_PrintHome.h"
#include "ui_Screen_SelftestAll.h"
#include "ui_Screen_Widgets.h"

bool isUploading = 0;
typedef struct {
    lv_obj_t *panel;
    lv_obj_t *title;
    lv_obj_t *time;
    lv_obj_t *button;
    lv_obj_t *viewAll;
    lv_obj_t *fields; /* hidden: error, code, text, title for the button */
} FaultRow;

static float nozzleDiameters[4] = {0.2f, 0.4f, 0.6f, 0.8f};
static bool isLinkStale = true; /* the code of the support page */
int chosenTab = 0;
bool isUploadingFromQuestion = 0;
lv_obj_t *ui_Screen_CustomerService = NULL;
static lv_obj_t *panelNavigation;
static lv_obj_t *buttonHome;
static lv_obj_t *imageService;
static lv_obj_t *buttonFiles;
static lv_obj_t *buttonSettings;
static lv_obj_t *buttonAxisMove;
static lv_obj_t *panelTabs;
static lv_obj_t *tabSupport;
static lv_obj_t *labelSupport;
static lv_obj_t *imageSupportLeft;
static lv_obj_t *imageSupportRight;
static lv_obj_t *tabErrors;
static lv_obj_t *labelErrors;
static lv_obj_t *imageErrorsLeft;
static lv_obj_t *imageErrorsRight;
static lv_obj_t *tabLogs;
static lv_obj_t *labelLogs;
static lv_obj_t *imageLogsLeft;
static lv_obj_t *imageLogsRight;
static lv_obj_t *tabMaintenance;
static lv_obj_t *labelMaintenance;
static lv_obj_t *dotMaintenance;
static lv_obj_t *imageMaintenanceLeft;
static lv_obj_t *imageMaintenanceRight;
static lv_obj_t *panelBody;
static lv_obj_t *panelSupport;
static lv_obj_t *qrcodeSupport;
static lv_obj_t *labelScan;
static lv_obj_t *panelErrors;
static lv_obj_t *panelErrorsHead;
static lv_obj_t *labelErrorCode;
static lv_obj_t *labelErrorTime;
static lv_obj_t *labelErrorSolution;
static lv_obj_t *panelErrorList;
static lv_obj_t *labelNoErrors;
static lv_obj_t *panelLogs;
static lv_obj_t *labelSelectWay;
static void *unused1[4] __attribute__((unused));
static lv_obj_t *buttonUploadLog;
static lv_obj_t *imageUploadLog;
static lv_obj_t *labelUploadLog;
static lv_obj_t *buttonSaveLog;
static lv_obj_t *imageSaveLog;
static lv_obj_t *labelSaveLog;
static lv_obj_t *panelUploadShade;
static lv_obj_t *panelUpload;
static lv_obj_t *labelUploadState;
static lv_obj_t *labelUploadPercent;
static lv_obj_t *labelUploadRest;
static lv_obj_t *buttonCancel;
static lv_obj_t *labelCancel;
static lv_obj_t *panelMaintenance;
static lv_obj_t *panelCare;
static lv_obj_t *labelCare;
static lv_obj_t *panelCareLine;
static lv_obj_t *panelRoutine;
static lv_obj_t *imageRoutine;
static lv_obj_t *dotRoutine;
static lv_obj_t *labelRoutine;
static lv_obj_t *panelParts;
static lv_obj_t *imageParts;
static lv_obj_t *dotParts;
static lv_obj_t *labelParts;
static lv_obj_t *panelCfsParts;
static lv_obj_t *imageCfsParts;
static lv_obj_t *dotCfsParts;
static lv_obj_t *labelCfsParts;
static lv_obj_t *panelAccessories;
static lv_obj_t *labelAccessories;
static lv_obj_t *panelAccessoriesLine;
static lv_obj_t *labelNozzle;
static lv_obj_t *labelNozzleMaterial;
static lv_obj_t *dropdownNozzle;
static lv_obj_t *tipShade;
static lv_obj_t *tipTitle;
static lv_obj_t *tipQrcode;
static lv_obj_t *tipScan;
static lv_obj_t *tipLaterButton;
static lv_obj_t *tipLater;
static lv_obj_t *tipDoneButton;
static lv_obj_t *tipDone;
static void (*tipDonePressed)(lv_event_t *);
static void (*tipLaterPressed)(lv_event_t *);
static lv_obj_t *shownPanel;
static lv_obj_t *shownTab;
static lv_obj_t *shownLabel;
static lv_obj_t *shownLeft;
static lv_obj_t *shownRight;
static bool isCompressShown;
static unsigned char nozzleIndex;
static unsigned char isNozzleListStyled;
static lv_style_t styleSelected;
static lv_style_t styleList;
static lv_style_t styleScrollbar;
lv_obj_t *panelCodeTest;

static void textarea_event_handler(lv_event_t *e);
static void ui_event_codeKeys(lv_event_t *e);
static void ui_event_codeClear(lv_event_t *e);
static void ui_event_codeBack(lv_event_t *e);
static void GoHome(lv_event_t *e);
static void GoToFiles(lv_event_t *e);
static void GoToSettings(lv_event_t *e);
static void GoToAxisMove(lv_event_t *e);
static void ui_event_buttonCancel(lv_event_t *e);
static void ui_event_logButton(lv_event_t *e);
static void UploadLog(void);
static void ShowUpload(int state, int percent, const char *serial);
static void ShowTab(int tab);
static void PlaceCareRows(void);
static void FitCareRow(const lv_obj_t *label, lv_obj_t *row);
static void ui_event_dropdownNozzle(lv_event_t *e);
static void ui_event_panelRoutine(lv_event_t *e);
static void ui_event_panelParts(lv_event_t *e);
static void ui_event_panelCfsParts(lv_event_t *e);
static void ShowSupportLink(void);

static void ui_event_buttonHome(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        GoHome(e);
}

static void ui_event_buttonFiles(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        GoToFiles(e);
}

static void ui_event_buttonSettings(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        GoToSettings(e);
}

static void ui_event_buttonAxisMove(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        GoToAxisMove(e);
}

static void ui_event_qrcodeSupport(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_LONG_PRESSED)
        lv_obj_clear_flag(panelCodeTest, LV_OBJ_FLAG_HIDDEN);
}

static void AskForState(lv_timer_t *timer)
{
    LV_UNUSED(timer);
    GetPrinterItem(UI_GET_DEVICE_STATE_PUSH, 2, "6");
    CmdGetNozzleDiameter();
}

static void ui_event_Screen_CustomerService(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_SCREEN_LOADED) {
        lv_timer_t *timer = lv_timer_create(AskForState, 50, NULL);
        lv_timer_set_repeat_count(timer, 1);
        ShowSupportLink();
    }
}

static void ui_event_tab(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_CLICKED) {
        if (target == tabSupport)
            ShowTab(0);
        if (target == tabErrors) {
            ShowTab(1);
            if (panelErrorList != NULL) {
                lv_obj_clean(panelErrorList);
                lv_obj_update_layout(panelErrorList);
                lv_obj_clear_flag(panelErrorList, LV_OBJ_FLAG_HIDDEN);
                ShowFaultHistory(1, panelErrorList);
            }
        }
        if (target == tabLogs) {
            ShowTab(2);
            isUploadingFromQuestion = false;
        }
        if (target == tabMaintenance)
            ShowTab(3);
    }
}

void CustomerServiceCloseQuestion(void)
{
    PlayTouchTone(1);
    CloseSelftestMsgbox();
}

void CustomerServiceUploadLog(void)
{
    PlayTouchTone(1);
    CloseSelftestMsgbox();
    if (!IsPrintIdle()) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_CustomerService.c:323", "can't upload log, because the print_state:%d ",
                 systemState.printState);
        ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
        return;
    }
    if (systemState.hasUser == 1) {
        if (wifiState == '1' || wiredState == '1') {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_CustomerService.c:331", "start upload log");
            isUploadingFromQuestion = true;
            SetPrinterItem(UI_SET_USER_EXPORT_LOG, 2, "2");
        } else {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_CustomerService.c:337", "don't have network");
            ShowMsgbox(textYouNeedToConnectToThe[GetLanguage()], NULL, 1000, lv_layer_top());
        }
        return;
    }
    logcImpl(1, "k1_horizontal_ui/ui_Screen_CustomerService.c:343", "don't have cxyuserinfo");
    ShowMsgbox(textYouNeedToBindTheCreality[GetLanguage()], NULL, 1000, lv_layer_top());
}

static void ui_event_closeFault(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *shade = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_CustomerService.c:353", "del the msgbox");
        lv_obj_del(shade);
    }
}

static void ShowFaultDetails(const char *title, const char *text, const char *link, char isWarning)
{
    unsigned char language = GetLanguage();
    lv_obj_t *shade = lv_obj_create(lv_layer_top());
    lv_obj_set_width(shade, 800);
    lv_obj_set_height(shade, 480);
    lv_obj_clear_flag(shade, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(shade, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(shade, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(shade, 180, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(shade, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(shade, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *dialog = lv_obj_create(shade);
    lv_obj_set_width(dialog, 418);
    lv_obj_set_height(dialog, 429);
    lv_obj_set_align(dialog, LV_ALIGN_CENTER);
    lv_obj_clear_flag(dialog, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(dialog, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(dialog, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(dialog, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(dialog, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(dialog, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_flex_flow(dialog, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(dialog, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_row(dialog, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *head = lv_obj_create(dialog);
    lv_obj_set_width(head, 418);
    lv_obj_set_height(head, 44);
    lv_obj_clear_flag(head, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(head, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(head, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(head, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *titleLabel = lv_label_create(head);
    lv_obj_set_width(titleLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(titleLabel, LV_SIZE_CONTENT);
    lv_obj_align(titleLabel, LV_ALIGN_CENTER, 0, 0);
    lv_label_set_text(titleLabel, title);
    lv_obj_set_style_text_color(titleLabel, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(titleLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(titleLabel, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(titleLabel, lv_font28.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *image = lv_img_create(head);
    char path[1024] = {0};
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
             isWarning != 0 ? "warningTips.png" : "errorTips.png");
    lv_img_set_src(image, path);
    lv_obj_set_size(image, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_align_to(image, titleLabel, LV_ALIGN_OUT_LEFT_MID, -5, 5);
    lv_obj_add_flag(image, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(image, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(image, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(image, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *textLabel = lv_label_create(dialog);
    lv_obj_set_width(textLabel, 362);
    lv_obj_set_height(textLabel, LV_SIZE_CONTENT);
    lv_obj_align_to(textLabel, titleLabel, LV_ALIGN_OUT_BOTTOM_MID, 0, 20);
    lv_label_set_long_mode(textLabel, LV_LABEL_LONG_WRAP);
    lv_label_set_recolor(textLabel, 1);
    lv_label_set_text(textLabel, text);
    lv_obj_set_style_text_color(textLabel, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(textLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(textLabel, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(textLabel, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *qrcode = lv_qrcode_create(dialog, 125, lv_color_hex(0xFFFFFF), lv_color_hex(0x2D2E31));
    lv_obj_set_size(qrcode, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    char code[256] = {0};
    snprintf(code, sizeof(code), link, 0);
    lv_qrcode_update(qrcode, code, strlen(code));
    lv_obj_align_to(qrcode, textLabel, LV_ALIGN_OUT_BOTTOM_MID, 0, 20);
    lv_obj_t *button = lv_btn_create(dialog);
    lv_obj_set_width(button, 146);
    lv_obj_set_height(button, 60);
    lv_obj_add_flag(button, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(button, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(button, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(button, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *okLabel = lv_label_create(button);
    lv_obj_set_width(okLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(okLabel, LV_SIZE_CONTENT);
    lv_obj_set_align(okLabel, LV_ALIGN_CENTER);
    lv_label_set_text(okLabel, textOK_1[language]);
    lv_obj_set_style_text_color(okLabel, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(okLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(okLabel, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(button, ui_event_closeFault, LV_EVENT_CLICKED, shade);
    HideSideBar();
}

static void ui_event_solution(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *fields = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        char text[1024] = {0};
        memcpy(text, lv_label_get_text(fields), strlen(lv_label_get_text(fields)));
        int levelvalue = atoi(strtok(text, "\t"));
        int errorcode = atoi(strtok(NULL, "\t"));
        char *content = strtok(NULL, "\t");
        char *title = strtok(NULL, "\t");
        logcImpl(1, "k1_horizontal_ui/ui_Screen_CustomerService.c:469",
                 "text value:%s levelvalue:%d, errorcode:%d, content:%s", lv_label_get_text(fields), levelvalue,
                 errorcode, content);
        char head[64] = {0};
        snprintf(head, sizeof(head), "[%s]", title);
        char link[256] = {0};
        char name[12] = {0};
        int stringRes = GetFaultName(name, 11, errorcode, 1);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_CustomerService.c:478",
                 "-----------custom service get error title string res:%d, title : %s, error : %d", stringRes, name,
                 errorcode);
        if (GetLanguage() == 0) {
            if (stringRes > 0) {
                snprintf(link, sizeof(link), "%s/%s", "https://wiki.creality.com/zh/printers-general-documents", name);
            } else {
                snprintf(link, sizeof(link), "%s", "https://wiki.creality.com/zh/printers-general-documents");
            }
        } else if (stringRes > 0) {
            snprintf(link, sizeof(link), "%s/%s", "https://wiki.creality.com/en/printers-general-documents", name);
        } else {
            snprintf(link, sizeof(link), "%s", "https://wiki.creality.com/en/printers-general-documents");
        }
        logcImpl(1, "k1_horizontal_ui/ui_Screen_CustomerService.c:494", "wiki is:%s", link);
        ShowFaultDetails(head, content, link, (unsigned int)GetFaultLevel(errorcode) <= 1);
    }
}

static FaultRow CreateFaultRow(lv_obj_t *parent, ErrorInfo info, const char *time, const char *viewAll, int error)
{
    FaultRow row;
    if (parent == NULL)
        RETURN_NOTHING;
    lv_coord_t w2 = lv_obj_get_width(parent) - 10;
    unsigned char language __attribute__((unused)) = GetLanguage();
    row.panel = lv_obj_create(parent);
    lv_obj_set_width(row.panel, w2);
    lv_obj_set_height(row.panel, 60);
    lv_obj_clear_flag(row.panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_side(row.panel, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(row.panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(row.panel, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(row.panel, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(row.panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(row.panel, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(row.panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    row.title = lv_label_create(row.panel);
    lv_obj_set_width(row.title, LV_SIZE_CONTENT);
    lv_obj_set_height(row.title, 30);
    lv_obj_align(row.title, LV_ALIGN_LEFT_MID, 20, 0);
    lv_label_set_text(row.title, info.title);
    lv_obj_set_style_text_color(row.title, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(row.title, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(row.title, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(row.title, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    row.time = lv_label_create(row.panel);
    lv_obj_set_width(row.time, LV_SIZE_CONTENT);
    lv_obj_set_height(row.time, 30);
    lv_obj_align(row.time, LV_ALIGN_CENTER, 0, 0);
    lv_label_set_text(row.time, time);
    lv_obj_set_style_text_color(row.time, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(row.time, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(row.time, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(row.time, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    row.button = lv_obj_create(row.panel);
    lv_obj_set_width(row.button, 165);
    lv_obj_set_height(row.button, 55);
    lv_obj_align(row.button, LV_ALIGN_RIGHT_MID, -20, 0);
    lv_obj_clear_flag(row.button, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_side(row.button, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(row.button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(row.button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(row.button, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(row.button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(row.button, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(row.button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(row.button, LV_OBJ_FLAG_CLICKABLE);
    row.viewAll = lv_label_create(row.button);
    lv_obj_set_width(row.viewAll, LV_SIZE_CONTENT);
    lv_obj_set_height(row.viewAll, LV_SIZE_CONTENT);
    lv_obj_align(row.viewAll, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_label_set_text(row.viewAll, viewAll);
    lv_obj_set_style_text_color(row.viewAll, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(row.viewAll, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(row.viewAll, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(row.viewAll, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(row.viewAll, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    row.fields = lv_label_create(row.panel);
    lv_obj_set_width(row.fields, LV_SIZE_CONTENT);
    lv_obj_set_height(row.fields, 30);
    lv_obj_align(row.fields, LV_ALIGN_RIGHT_MID, -10, 0);
    char fields[1024] = {0};
    snprintf(fields, sizeof(fields), "%d\t%d\t%s\t%s", error, info.code, info.text, info.title);
    lv_label_set_text(row.fields, fields);
    lv_obj_add_flag(row.fields, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(row.button, ui_event_solution, LV_EVENT_CLICKED, row.fields);
    return row;
}

static lv_obj_t *CreateFaultCard(lv_obj_t *parent, ErrorInfo info, const char *time, const char *viewAll, int error)
{
    LV_UNUSED(time);
    LV_UNUSED(viewAll);
    LV_UNUSED(error);
    if (parent == NULL)
        return NULL;
    lv_coord_t w2 = lv_obj_get_width(parent) - 28;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_CustomerService.c:594", "---------width : %d", w2);
    unsigned char language __attribute__((unused)) = GetLanguage();
    lv_obj_t *panel = lv_obj_create(parent);
    lv_obj_set_width(panel, w2);
    lv_obj_set_height(panel, LV_SIZE_CONTENT);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(panel, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_radius(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x333435), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panel, lv_color_hex(0x3B3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_row(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panel, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *head = lv_obj_create(panel);
    lv_obj_set_width(head, w2);
    lv_obj_set_height(head, 55);
    lv_obj_set_y(head, 0);
    lv_obj_set_style_bg_opa(head, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(head, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(head, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *image = lv_img_create(head);
    char path[1024] = {0};
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "errorTips.png");
    lv_img_set_src(image, path);
    lv_obj_set_size(image, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_align(image, LV_ALIGN_TOP_LEFT, 15, 11);
    lv_obj_add_flag(image, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(image, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(image, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(image, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *title = lv_label_create(head);
    lv_obj_set_width(title, LV_SIZE_CONTENT);
    lv_obj_set_height(title, LV_SIZE_CONTENT);
    lv_obj_align_to(title, image, LV_ALIGN_OUT_RIGHT_TOP, 4, 2);
    lv_label_set_text_fmt(title, "[%s]", info.title);
    lv_obj_set_style_text_color(title, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(title, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *body = lv_obj_create(panel);
    lv_obj_set_width(body, w2);
    lv_obj_set_height(body, LV_SIZE_CONTENT);
    lv_obj_set_y(body, 55);
    lv_obj_set_style_bg_opa(body, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(body, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(body, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *text = lv_label_create(body);
    lv_obj_set_width(text, w2 - 70);
    lv_obj_set_height(text, LV_SIZE_CONTENT);
    lv_obj_align(text, LV_ALIGN_TOP_LEFT, 63, -3);
    lv_label_set_long_mode(text, LV_LABEL_LONG_WRAP);
    lv_label_set_text(text, info.text);
    lv_obj_set_style_text_color(text, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    switch (info.level) {
    case 1:
        snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "warningTips.png");
        lv_img_set_src(image, path);
        break;
    case 2:
        lv_img_set_src(image, path);
        break;
    case 3:
        lv_img_set_src(image, path);
        break;
    default:
        lv_img_set_src(image, path);
        break;
    }
    return panel;
}

void ui_Screen_CustomerService_screen_init(void)
{
    static const char *codeKeys[] = {
        "1", "2", "3", "\n", "4", "5", "6", "\n", "7", "8", "9", "\n", LV_SYMBOL_BACKSPACE, "0", LV_SYMBOL_NEW_LINE,
        ""};
    unsigned char language = GetLanguage();
    ui_Screen_CustomerService = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_Screen_CustomerService, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(ui_Screen_CustomerService, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_Screen_CustomerService, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_blend_mode(ui_Screen_CustomerService, LV_BLEND_MODE_NORMAL, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelNavigation = lv_obj_create(ui_Screen_CustomerService);
    lv_obj_set_width(panelNavigation, 80);
    lv_obj_set_height(panelNavigation, 480);
    lv_obj_clear_flag(panelNavigation, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_side(panelNavigation, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonHome = lv_btn_create(panelNavigation);
    lv_obj_set_width(buttonHome, 80);
    lv_obj_set_height(buttonHome, 96);
    lv_obj_set_x(buttonHome, 0);
    lv_obj_set_y(buttonHome, 0);
    lv_obj_add_flag(buttonHome, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonHome, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_img_src(buttonHome, &ui_img_shared_80x96_3, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonHome, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(buttonHome, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonHome, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonHome, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    buttonAxisMove = lv_btn_create(panelNavigation);
    lv_obj_set_width(buttonAxisMove, 80);
    lv_obj_set_height(buttonAxisMove, 96);
    lv_obj_align_to(buttonAxisMove, buttonHome, LV_ALIGN_OUT_BOTTOM_MID, 0, 0);
    lv_obj_add_flag(buttonAxisMove, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonAxisMove, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_img_src(buttonAxisMove, &ui_img_shared_80x96_5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonAxisMove, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonAxisMove, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonAxisMove, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(buttonAxisMove, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    buttonFiles = lv_btn_create(panelNavigation);
    lv_obj_set_width(buttonFiles, 80);
    lv_obj_set_height(buttonFiles, 96);
    lv_obj_align_to(buttonFiles, buttonAxisMove, LV_ALIGN_OUT_BOTTOM_MID, 0, 0);
    lv_obj_add_flag(buttonFiles, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonFiles, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_img_src(buttonFiles, &ui_img_shared_80x96_1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonFiles, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonFiles, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonFiles, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(buttonFiles, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    buttonSettings = lv_btn_create(panelNavigation);
    lv_obj_set_width(buttonSettings, 80);
    lv_obj_set_height(buttonSettings, 96);
    lv_obj_align_to(buttonSettings, buttonFiles, LV_ALIGN_OUT_BOTTOM_MID, 0, 0);
    lv_obj_add_flag(buttonSettings, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonSettings, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_img_src(buttonSettings, &ui_img_shared_80x96_9, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonSettings, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonSettings, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonSettings, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(buttonSettings, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    imageService = lv_img_create(panelNavigation);
    lv_img_set_src(imageService, &ui_img_shared_80x96_8);
    lv_obj_set_width(imageService, 80);
    lv_obj_set_height(imageService, LV_SIZE_CONTENT);
    lv_obj_align_to(imageService, buttonSettings, LV_ALIGN_OUT_BOTTOM_MID, 0, 0);
    lv_obj_add_flag(imageService, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageService, LV_OBJ_FLAG_SCROLLABLE);
    panelTabs = lv_obj_create(ui_Screen_CustomerService);
    lv_obj_set_width(panelTabs, 720);
    lv_obj_set_height(panelTabs, 50);
    lv_obj_set_x(panelTabs, 80);
    lv_obj_set_y(panelTabs, 0);
    lv_obj_clear_flag(panelTabs, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelTabs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelTabs, lv_color_hex(0x121212), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelTabs, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelTabs, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelTabs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelTabs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_flex_flow(panelTabs, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(panelTabs, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    lv_obj_set_style_pad_column(panelTabs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageSupportLeft = lv_img_create(panelTabs);
    char leftPath[256] = {0};
    snprintf(leftPath, sizeof(leftPath), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "TilteLeftstyle.png");
    lv_img_set_src(imageSupportLeft, leftPath);
    lv_obj_set_width(imageSupportLeft, LV_SIZE_CONTENT);
    lv_obj_set_height(imageSupportLeft, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageSupportLeft, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageSupportLeft, LV_OBJ_FLAG_SCROLLABLE);
    tabSupport = lv_obj_create(panelTabs);
    lv_obj_set_width(tabSupport, 165);
    lv_obj_set_height(tabSupport, 45);
    lv_obj_add_flag(tabSupport, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(tabSupport, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(tabSupport, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(tabSupport, lv_color_hex(0x121212), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(tabSupport, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(tabSupport, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(tabSupport, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelSupport = lv_label_create(tabSupport);
    lv_obj_set_width(labelSupport, LV_SIZE_CONTENT);
    lv_obj_set_height(labelSupport, LV_SIZE_CONTENT);
    lv_obj_set_align(labelSupport, LV_ALIGN_CENTER);
    if (strcmp(GetSystemConfig().modelStr, "Z2") == 0 || strcmp(GetSystemConfig().modelStr, "GS-04") == 0) {
        lv_label_set_text(labelSupport, textSupport[language]);
    } else {
        lv_label_set_text(labelSupport, textWiki[language]);
    }
    lv_obj_set_style_text_color(labelSupport, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelSupport, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelSupport, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(labelSupport, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(labelSupport, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(labelSupport, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(labelSupport, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageSupportRight = lv_img_create(panelTabs);
    char rightPath[256] = {0};
    snprintf(rightPath, sizeof(rightPath), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "TitleRightstyle.png");
    lv_img_set_src(imageSupportRight, rightPath);
    lv_obj_set_width(imageSupportRight, LV_SIZE_CONTENT);
    lv_obj_set_height(imageSupportRight, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageSupportRight, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageSupportRight, LV_OBJ_FLAG_SCROLLABLE);
    imageErrorsLeft = lv_img_create(panelTabs);
    memset(leftPath, 0, sizeof(leftPath));
    snprintf(leftPath, sizeof(leftPath), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "TilteLeftstyle.png");
    lv_img_set_src(imageErrorsLeft, leftPath);
    lv_obj_set_width(imageErrorsLeft, LV_SIZE_CONTENT);
    lv_obj_set_height(imageErrorsLeft, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageErrorsLeft, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageErrorsLeft, LV_OBJ_FLAG_SCROLLABLE);
    tabErrors = lv_obj_create(panelTabs);
    lv_obj_set_width(tabErrors, 165);
    lv_obj_set_height(tabErrors, 44);
    lv_obj_add_flag(tabErrors, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(tabErrors, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(tabErrors, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(tabErrors, lv_color_hex(0x121212), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(tabErrors, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(tabErrors, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(tabErrors, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelErrors = lv_label_create(tabErrors);
    lv_obj_set_width(labelErrors, LV_SIZE_CONTENT);
    lv_obj_set_height(labelErrors, LV_SIZE_CONTENT);
    lv_obj_set_align(labelErrors, LV_ALIGN_CENTER);
    lv_label_set_text(labelErrors, textErrorHistory[language]);
    lv_obj_set_style_text_color(labelErrors, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelErrors, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelErrors, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(labelErrors, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(labelErrors, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(labelErrors, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(labelErrors, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageErrorsRight = lv_img_create(panelTabs);
    memset(rightPath, 0, sizeof(rightPath));
    snprintf(rightPath, sizeof(rightPath), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "TitleRightstyle.png");
    lv_img_set_src(imageErrorsRight, rightPath);
    lv_obj_set_width(imageErrorsRight, LV_SIZE_CONTENT);
    lv_obj_set_height(imageErrorsRight, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageErrorsRight, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageErrorsRight, LV_OBJ_FLAG_SCROLLABLE);
    imageLogsLeft = lv_img_create(panelTabs);
    memset(leftPath, 0, sizeof(leftPath));
    snprintf(leftPath, sizeof(leftPath), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "TilteLeftstyle.png");
    lv_img_set_src(imageLogsLeft, leftPath);
    lv_obj_set_width(imageLogsLeft, LV_SIZE_CONTENT);
    lv_obj_set_height(imageLogsLeft, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageLogsLeft, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageLogsLeft, LV_OBJ_FLAG_SCROLLABLE);
    tabLogs = lv_obj_create(panelTabs);
    lv_obj_set_width(tabLogs, 165);
    lv_obj_set_height(tabLogs, 45);
    lv_obj_add_flag(tabLogs, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(tabLogs, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(tabLogs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(tabLogs, lv_color_hex(0x121212), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(tabLogs, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(tabLogs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(tabLogs, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelLogs = lv_label_create(tabLogs);
    lv_obj_set_width(labelLogs, LV_SIZE_CONTENT);
    lv_obj_set_height(labelLogs, LV_SIZE_CONTENT);
    lv_obj_set_align(labelLogs, LV_ALIGN_CENTER);
    lv_label_set_text(labelLogs, textLogs[language]);
    lv_obj_set_style_text_color(labelLogs, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelLogs, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelLogs, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(labelLogs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(labelLogs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(labelLogs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(labelLogs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageLogsRight = lv_img_create(panelTabs);
    memset(rightPath, 0, sizeof(rightPath));
    snprintf(rightPath, sizeof(rightPath), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "TitleRightstyle.png");
    lv_img_set_src(imageLogsRight, rightPath);
    lv_obj_set_width(imageLogsRight, LV_SIZE_CONTENT);
    lv_obj_set_height(imageLogsRight, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageLogsRight, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageLogsRight, LV_OBJ_FLAG_SCROLLABLE);
    imageMaintenanceLeft = lv_img_create(panelTabs);
    memset(leftPath, 0, sizeof(leftPath));
    snprintf(leftPath, sizeof(leftPath), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "TilteLeftstyle.png");
    lv_img_set_src(imageMaintenanceLeft, leftPath);
    lv_obj_set_width(imageMaintenanceLeft, LV_SIZE_CONTENT);
    lv_obj_set_height(imageMaintenanceLeft, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageMaintenanceLeft, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageMaintenanceLeft, LV_OBJ_FLAG_SCROLLABLE);
    tabMaintenance = lv_obj_create(panelTabs);
    lv_obj_set_width(tabMaintenance, 165);
    lv_obj_set_height(tabMaintenance, 45);
    lv_obj_add_flag(tabMaintenance, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(tabMaintenance, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(tabMaintenance, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(tabMaintenance, lv_color_hex(0x121212), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(tabMaintenance, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(tabMaintenance, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(tabMaintenance, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelMaintenance = lv_label_create(tabMaintenance);
    lv_obj_set_width(labelMaintenance, LV_SIZE_CONTENT);
    lv_obj_set_height(labelMaintenance, LV_SIZE_CONTENT);
    lv_obj_set_align(labelMaintenance, LV_ALIGN_CENTER);
    lv_label_set_text(labelMaintenance, textMaintenance[language]);
    lv_obj_set_style_text_color(labelMaintenance, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelMaintenance, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelMaintenance, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(labelMaintenance, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(labelMaintenance, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(labelMaintenance, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(labelMaintenance, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    dotMaintenance = lv_obj_create(tabMaintenance);
    lv_obj_set_width(dotMaintenance, 6);
    lv_obj_set_height(dotMaintenance, 6);
    lv_obj_align_to(dotMaintenance, labelMaintenance, LV_ALIGN_OUT_RIGHT_TOP, 1, 0);
    lv_obj_set_style_radius(dotMaintenance, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(dotMaintenance, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(dotMaintenance, lv_color_hex(0xFF4848), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(dotMaintenance, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(dotMaintenance, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(dotMaintenance, LV_OBJ_FLAG_HIDDEN);
    imageMaintenanceRight = lv_img_create(panelTabs);
    memset(rightPath, 0, sizeof(rightPath));
    snprintf(rightPath, sizeof(rightPath), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "TitleRightstyle.png");
    lv_img_set_src(imageMaintenanceRight, rightPath);
    lv_obj_set_width(imageMaintenanceRight, LV_SIZE_CONTENT);
    lv_obj_set_height(imageMaintenanceRight, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageMaintenanceRight, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageMaintenanceRight, LV_OBJ_FLAG_SCROLLABLE);
    panelBody = lv_obj_create(ui_Screen_CustomerService);
    lv_obj_set_width(panelBody, 720);
    lv_obj_set_height(panelBody, 430);
    lv_obj_set_x(panelBody, 80);
    lv_obj_set_y(panelBody, 50);
    lv_obj_clear_flag(panelBody, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelBody, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelBody, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelBody, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelSupport = lv_obj_create(panelBody);
    lv_obj_set_width(panelSupport, 696);
    lv_obj_set_height(panelSupport, 406);
    lv_obj_set_x(panelSupport, 12);
    lv_obj_set_y(panelSupport, 12);
    lv_obj_clear_flag(panelSupport, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelSupport, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelSupport, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelSupport, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelSupport, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelSupport, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelSupport, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelSupport, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelSupport, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    qrcodeSupport = lv_qrcode_create(panelSupport, 160, lv_color_hex(0xFFFFFF), lv_color_hex(0x2D2E31));
    lv_obj_set_width(qrcodeSupport, 160);
    lv_obj_set_height(qrcodeSupport, 160);
    char wikiLink[256] = {0};
    if (deviceModel == 1015) {
        snprintf(wikiLink, sizeof(wikiLink), "https://wiki.creality.com/en/k2-flagship-series/k2");
    } else if (deviceModel == 1014) {
        snprintf(wikiLink, sizeof(wikiLink), "https://wiki.creality.com/en/k2-flagship-series/k2-pro");
    } else if (deviceModel == 1017) {
        snprintf(wikiLink, sizeof(wikiLink), "https://wiki.creality.com/zh/sermoon-series/sermoon-m300/user-manual");
    } else {
        snprintf(wikiLink, sizeof(wikiLink), "https://wiki.creality.com/en/k2-flagship-series/k2-plus");
    }
    lv_qrcode_update(qrcodeSupport, wikiLink, strlen(wikiLink));
    lv_obj_align(qrcodeSupport, LV_ALIGN_TOP_MID, 0, 85);
    lv_obj_add_flag(qrcodeSupport, LV_OBJ_FLAG_CLICKABLE);
    labelScan = lv_label_create(panelSupport);
    lv_obj_set_width(labelScan, lv_pct(96));
    lv_obj_set_height(labelScan, LV_SIZE_CONTENT);
    lv_obj_align(labelScan, LV_ALIGN_TOP_MID, 0, 259);
    if (strcmp(GetSystemConfig().modelStr, "Z2") == 0 || strcmp(GetSystemConfig().modelStr, "GS-04") == 0) {
        lv_label_set_text(labelScan, textScanToContactCustomerService[language]);
    } else {
        lv_label_set_text(labelScan, textScanToViewWiki[language]);
    }
    lv_obj_set_style_text_color(labelScan, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelScan, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(labelScan, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelScan, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(buttonHome, ui_event_buttonHome, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonFiles, ui_event_buttonFiles, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonSettings, ui_event_buttonSettings, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonAxisMove, ui_event_buttonAxisMove, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(qrcodeSupport, ui_event_qrcodeSupport, LV_EVENT_LONG_PRESSED, NULL);
    panelErrors = lv_obj_create(panelBody);
    lv_obj_set_width(panelErrors, 720);
    lv_obj_set_height(panelErrors, 430);
    lv_obj_set_x(panelErrors, 0);
    lv_obj_set_y(panelErrors, 0);
    lv_obj_clear_flag(panelErrors, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelErrors, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelErrors, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelErrors, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelErrors, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelErrors, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelErrors, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelErrorsHead = lv_obj_create(panelErrors);
    lv_obj_set_width(panelErrorsHead, 660);
    lv_obj_set_height(panelErrorsHead, 60);
    lv_obj_align(panelErrorsHead, LV_ALIGN_TOP_MID, 0, 2);
    lv_obj_clear_flag(panelErrorsHead, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelErrorsHead, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelErrorsHead, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelErrorsHead, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelErrorsHead, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelErrorsHead, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelErrorsHead, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelErrorsHead, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelErrorsHead, LV_OBJ_FLAG_HIDDEN);
    labelErrorCode = lv_label_create(panelErrorsHead);
    lv_obj_set_width(labelErrorCode, LV_SIZE_CONTENT);
    lv_obj_set_height(labelErrorCode, 30);
    lv_obj_align(labelErrorCode, LV_ALIGN_LEFT_MID, 10, 0);
    lv_label_set_text(labelErrorCode, textErrorCode[language]);
    lv_obj_set_style_text_color(labelErrorCode, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelErrorCode, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelErrorCode, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelErrorCode, 7, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(labelErrorCode, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(labelErrorCode, LV_OBJ_FLAG_HIDDEN);
    labelErrorTime = lv_label_create(panelErrorsHead);
    lv_obj_set_width(labelErrorTime, LV_SIZE_CONTENT);
    lv_obj_set_height(labelErrorTime, 30);
    lv_obj_align(labelErrorTime, LV_ALIGN_CENTER, 0, 0);
    lv_label_set_text(labelErrorTime, textTimeOfOccurrence[language]);
    lv_obj_set_style_text_color(labelErrorTime, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelErrorTime, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelErrorTime, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(labelErrorTime, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(labelErrorTime, LV_OBJ_FLAG_HIDDEN);
    labelErrorSolution = lv_label_create(panelErrorsHead);
    lv_obj_set_width(labelErrorSolution, LV_SIZE_CONTENT);
    lv_obj_set_height(labelErrorSolution, 30);
    lv_obj_align(labelErrorSolution, LV_ALIGN_RIGHT_MID, -15, 0);
    lv_label_set_text(labelErrorSolution, textSolution[language]);
    lv_obj_set_style_text_color(labelErrorSolution, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelErrorSolution, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelErrorSolution, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelErrorSolution, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(labelErrorSolution, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(labelErrorSolution, LV_OBJ_FLAG_HIDDEN);
    labelNoErrors = lv_label_create(panelErrors);
    lv_obj_set_width(labelNoErrors, LV_SIZE_CONTENT);
    lv_obj_set_height(labelNoErrors, 36);
    lv_obj_set_align(labelNoErrors, LV_ALIGN_CENTER);
    lv_label_set_text(labelNoErrors, textNothingHere_1[language]);
    lv_obj_set_style_text_color(labelNoErrors, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNoErrors, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelNoErrors, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNoErrors, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_long_mode(labelNoErrors, LV_LABEL_LONG_SCROLL_CIRCULAR);
    panelErrorList = lv_obj_create(panelErrors);
    lv_obj_set_width(panelErrorList, 720);
    lv_obj_set_height(panelErrorList, 400);
    lv_obj_align(panelErrorList, LV_ALIGN_TOP_MID, 0, 15);
    lv_obj_set_style_bg_color(panelErrorList, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelErrorList, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelErrorList, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelErrorList, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelErrorList, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelErrorList, 14, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelErrorList, 11, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_flex_flow(panelErrorList, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_border_width(panelErrorList, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_scrollbar_mode(panelErrorList, LV_SCROLLBAR_MODE_OFF);
    panelLogs = lv_obj_create(panelBody);
    lv_obj_set_width(panelLogs, 696);
    lv_obj_set_height(panelLogs, 406);
    lv_obj_set_x(panelLogs, 12);
    lv_obj_set_y(panelLogs, 12);
    lv_obj_clear_flag(panelLogs, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelLogs, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelLogs, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelLogs, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelLogs, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelLogs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelSelectWay = lv_label_create(panelLogs);
    lv_obj_set_width(labelSelectWay, LV_SIZE_CONTENT);
    lv_obj_set_height(labelSelectWay, 28);
    lv_obj_set_x(labelSelectWay, 23);
    lv_obj_set_y(labelSelectWay, 20);
    lv_obj_set_align(labelSelectWay, LV_ALIGN_TOP_LEFT);
    lv_label_set_text(labelSelectWay, textPleaseSelectAReportingMethod[language]);
    lv_obj_set_style_text_color(labelSelectWay, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelSelectWay, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelSelectWay, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonUploadLog = lv_btn_create(panelLogs);
    lv_obj_set_width(buttonUploadLog, 296);
    lv_obj_set_height(buttonUploadLog, 106);
    lv_obj_align_to(buttonUploadLog, labelSelectWay, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 10);
    lv_obj_add_flag(buttonUploadLog, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonUploadLog, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonUploadLog, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonUploadLog, lv_color_hex(0x38393B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonUploadLog, lv_color_hex(0x515357), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonUploadLog, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonUploadLog, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(buttonUploadLog, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonUploadLog, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(buttonUploadLog, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonUploadLog, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageUploadLog = lv_img_create(buttonUploadLog);
    char logPath[256] = {0};
    snprintf(logPath, sizeof(logPath), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "uploadtips.png");
    lv_img_set_src(imageUploadLog, logPath);
    lv_obj_set_width(imageUploadLog, LV_SIZE_CONTENT);
    lv_obj_set_height(imageUploadLog, LV_SIZE_CONTENT);
    lv_obj_align(imageUploadLog, LV_ALIGN_CENTER, 0, -18);
    lv_obj_add_flag(imageUploadLog, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_add_flag(imageUploadLog, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(imageUploadLog, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageUploadLog, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelUploadLog = lv_label_create(buttonUploadLog);
    lv_obj_set_width(labelUploadLog, lv_pct(100));
    lv_obj_set_height(labelUploadLog, LV_SIZE_CONTENT);
    lv_obj_align(labelUploadLog, LV_ALIGN_CENTER, 0, 20);
    lv_label_set_long_mode(labelUploadLog, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelUploadLog, textErrorReporting[language]);
    lv_obj_set_style_text_align(labelUploadLog, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelUploadLog, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonSaveLog = lv_btn_create(panelLogs);
    lv_obj_set_width(buttonSaveLog, 296);
    lv_obj_set_height(buttonSaveLog, LV_SIZE_CONTENT);
    lv_obj_align_to(buttonSaveLog, buttonUploadLog, LV_ALIGN_OUT_RIGHT_TOP, 25, 0);
    lv_obj_add_flag(buttonSaveLog, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonSaveLog, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonSaveLog, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonSaveLog, lv_color_hex(0x38393B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonSaveLog, lv_color_hex(0x515357), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonSaveLog, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonSaveLog, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(buttonSaveLog, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonSaveLog, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(buttonSaveLog, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonSaveLog, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_min_height(buttonSaveLog, 106, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageSaveLog = lv_img_create(buttonSaveLog);
    memset(logPath, 0, sizeof(logPath));
    snprintf(logPath, sizeof(logPath), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "localexporttips.png");
    lv_img_set_src(imageSaveLog, logPath);
    lv_obj_set_width(imageSaveLog, LV_SIZE_CONTENT);
    lv_obj_set_height(imageSaveLog, LV_SIZE_CONTENT);
    lv_obj_align(imageSaveLog, LV_ALIGN_TOP_MID, 0, 10);
    lv_obj_add_flag(imageSaveLog, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_add_flag(imageSaveLog, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(imageSaveLog, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageSaveLog, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelSaveLog = lv_label_create(buttonSaveLog);
    lv_obj_set_width(labelSaveLog, lv_pct(100));
    lv_obj_set_height(labelSaveLog, LV_SIZE_CONTENT);
    lv_obj_align(labelSaveLog, LV_ALIGN_TOP_MID, 0, 50);
    lv_label_set_long_mode(labelSaveLog, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelSaveLog, textSaveTheLogToAUSB[language]);
    lv_obj_set_style_text_align(labelSaveLog, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelSaveLog, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(buttonUploadLog, ui_event_logButton, LV_EVENT_ALL, "2");
    lv_obj_add_event_cb(buttonSaveLog, ui_event_logButton, LV_EVENT_ALL, "3");
    panelUploadShade = lv_obj_create(ui_Screen_CustomerService);
    lv_obj_set_width(panelUploadShade, 800);
    lv_obj_set_height(panelUploadShade, 480);
    lv_obj_set_style_radius(panelUploadShade, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelUploadShade, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelUploadShade, 210, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelUploadShade, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelUploadShade, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelUploadShade, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelUploadShade, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelUploadShade, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelUploadShade, LV_OBJ_FLAG_HIDDEN);
    panelUpload = lv_obj_create(panelUploadShade);
    lv_obj_set_width(panelUpload, 418);
    lv_obj_set_height(panelUpload, 313);
    lv_obj_set_x(panelUpload, 191);
    lv_obj_set_y(panelUpload, 67);
    lv_obj_clear_flag(panelUpload, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelUpload, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelUpload, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelUpload, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelUpload, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelUpload, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelUpload, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelUpload, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelUpload, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelUploadState = lv_label_create(panelUpload);
    lv_obj_set_width(labelUploadState, LV_SIZE_CONTENT);
    lv_obj_set_height(labelUploadState, LV_SIZE_CONTENT);
    lv_obj_align(labelUploadState, LV_ALIGN_TOP_MID, 0, 64);
    lv_label_set_long_mode(labelUploadState, LV_LABEL_LONG_SCROLL);
    lv_label_set_text(labelUploadState, textUploading[language]);
    lv_obj_set_style_text_color(labelUploadState, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelUploadState, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelUploadState, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelUploadState, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelUploadPercent = lv_label_create(panelUpload);
    lv_obj_set_width(labelUploadPercent, 338);
    lv_obj_set_height(labelUploadPercent, 172);
    lv_obj_align(labelUploadPercent, LV_ALIGN_TOP_MID, 0, 111);
    lv_label_set_long_mode(labelUploadPercent, LV_LABEL_LONG_WRAP);
    lv_label_set_recolor(labelUploadPercent, 1);
    lv_label_set_text(labelUploadPercent, "");
    lv_obj_set_style_text_color(labelUploadPercent, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelUploadPercent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelUploadPercent, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelUploadPercent, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelUploadRest = lv_label_create(panelUpload);
    lv_obj_set_width(labelUploadRest, 338);
    lv_obj_set_height(labelUploadRest, 172);
    lv_obj_align(labelUploadRest, LV_ALIGN_TOP_MID, 0, 156);
    lv_label_set_long_mode(labelUploadRest, LV_LABEL_LONG_WRAP);
    lv_label_set_recolor(labelUploadRest, 1);
    lv_label_set_text(labelUploadRest, "大致还需要12分钟");
    lv_obj_set_style_text_color(labelUploadRest, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelUploadRest, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelUploadRest, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelUploadRest, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(labelUploadRest, LV_OBJ_FLAG_HIDDEN);
    buttonCancel = lv_btn_create(panelUpload);
    lv_obj_set_width(buttonCancel, 146);
    lv_obj_set_height(buttonCancel, 60);
    lv_obj_align(buttonCancel, LV_ALIGN_TOP_MID, 0, 226);
    lv_obj_add_flag(buttonCancel, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonCancel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonCancel, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonCancel, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonCancel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonCancel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonCancel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelCancel = lv_label_create(buttonCancel);
    lv_obj_set_width(labelCancel, LV_SIZE_CONTENT);
    lv_obj_set_height(labelCancel, LV_SIZE_CONTENT);
    lv_obj_set_align(labelCancel, LV_ALIGN_CENTER);
    lv_label_set_text(labelCancel, textCancel_1[language]);
    lv_obj_set_style_text_color(labelCancel, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelCancel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelCancel, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(buttonCancel, ui_event_buttonCancel, LV_EVENT_ALL, panelUploadShade);
    lv_obj_add_event_cb(ui_Screen_CustomerService, ui_event_Screen_CustomerService, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(tabSupport, ui_event_tab, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(tabErrors, ui_event_tab, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(tabLogs, ui_event_tab, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(tabMaintenance, ui_event_tab, LV_EVENT_ALL, NULL);
    panelCodeTest = lv_obj_create(ui_Screen_CustomerService);
    lv_obj_set_width(panelCodeTest, 696);
    lv_obj_set_height(panelCodeTest, 406);
    lv_obj_set_x(panelCodeTest, 92);
    lv_obj_set_y(panelCodeTest, 62);
    lv_obj_clear_flag(panelCodeTest, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelCodeTest, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelCodeTest, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelCodeTest, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelCodeTest, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelCodeTest, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *input = lv_textarea_create(panelCodeTest);
    lv_textarea_set_one_line(input, 1);
    lv_obj_set_width(input, 300);
    lv_obj_set_height(input, 50);
    lv_obj_align(input, LV_ALIGN_TOP_LEFT, 10, 10);
    lv_obj_add_event_cb(input, textarea_event_handler, LV_EVENT_READY, input);
    lv_obj_add_state(input, LV_STATE_FOCUSED);
    lv_obj_t *buttons = lv_btnmatrix_create(panelCodeTest);
    lv_obj_set_size(buttons, 300, 200);
    lv_obj_align_to(buttons, input, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 10);
    lv_obj_add_event_cb(buttons, ui_event_codeKeys, LV_EVENT_VALUE_CHANGED, input);
    lv_obj_clear_flag(buttons, LV_OBJ_FLAG_CLICK_FOCUSABLE);
    lv_btnmatrix_set_map(buttons, codeKeys);
    lv_obj_t *clear = lv_btn_create(panelCodeTest);
    lv_obj_set_width(clear, 146);
    lv_obj_set_height(clear, 60);
    lv_obj_align(clear, LV_ALIGN_TOP_RIGHT, 0, 10);
    lv_obj_add_flag(clear, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(clear, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(clear, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(clear, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(clear, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(clear, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(clear, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(clear, ui_event_codeClear, LV_EVENT_ALL, input);
    lv_obj_t *clearLabel = lv_label_create(clear);
    lv_obj_set_width(clearLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(clearLabel, LV_SIZE_CONTENT);
    lv_obj_set_align(clearLabel, LV_ALIGN_CENTER);
    lv_label_set_text(clearLabel, "清零");
    lv_obj_set_style_text_color(clearLabel, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(clearLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(clearLabel, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(clearLabel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *back = lv_btn_create(panelCodeTest);
    lv_obj_set_width(back, 146);
    lv_obj_set_height(back, 60);
    lv_obj_align(back, LV_ALIGN_TOP_RIGHT, 0, 80);
    lv_obj_add_flag(back, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(back, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(back, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(back, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(back, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(back, ui_event_codeBack, LV_EVENT_ALL, panelCodeTest);
    lv_obj_t *backLabel = lv_label_create(back);
    lv_obj_set_width(backLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(backLabel, LV_SIZE_CONTENT);
    lv_obj_set_align(backLabel, LV_ALIGN_CENTER);
    lv_label_set_text(backLabel, "返回");
    lv_obj_set_style_text_color(backLabel, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(backLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(backLabel, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(backLabel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelCodeTest, LV_OBJ_FLAG_HIDDEN);
    panelMaintenance = lv_obj_create(panelBody);
    lv_obj_set_width(panelMaintenance, 720);
    lv_obj_set_height(panelMaintenance, 430);
    lv_obj_clear_flag(panelMaintenance, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelMaintenance, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelMaintenance, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelMaintenance, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelMaintenance, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelMaintenance, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelCare = lv_obj_create(panelMaintenance);
    lv_obj_set_width(panelCare, 348);
    lv_obj_set_height(panelCare, 406);
    lv_obj_set_x(panelCare, 12);
    lv_obj_set_align(panelCare, LV_ALIGN_LEFT_MID);
    lv_obj_clear_flag(panelCare, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelCare, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelCare, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelCare, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelCare, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelCare, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelCare = lv_label_create(panelCare);
    lv_obj_set_width(labelCare, 320);
    lv_obj_set_height(labelCare, LV_SIZE_CONTENT);
    lv_obj_set_x(labelCare, 14);
    lv_obj_set_y(labelCare, 12);
    lv_obj_set_align(labelCare, LV_ALIGN_TOP_LEFT);
    lv_label_set_text(labelCare, textPrinterAndCFS[language]);
    lv_obj_set_style_text_color(labelCare, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelCare, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelCare, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(labelCare, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelCareLine = lv_obj_create(panelCare);
    lv_obj_set_width(panelCareLine, 330);
    lv_obj_set_height(panelCareLine, 1);
    lv_obj_set_y(panelCareLine, 57);
    lv_obj_set_align(panelCareLine, LV_ALIGN_TOP_MID);
    lv_obj_clear_flag(panelCareLine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelCareLine, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelCareLine, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelCareLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelCareLine, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelCareLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelRoutine = lv_obj_create(panelCare);
    lv_obj_set_width(panelRoutine, 348);
    lv_obj_set_height(panelRoutine, 60);
    lv_obj_set_y(panelRoutine, 70);
    lv_obj_set_align(panelRoutine, LV_ALIGN_TOP_MID);
    lv_obj_set_style_bg_color(panelRoutine, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelRoutine, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelRoutine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(panelRoutine, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelRoutine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageRoutine = lv_img_create(panelRoutine);
    lv_img_set_src(imageRoutine, &ui_img_shared_14x28);
    lv_obj_set_width(imageRoutine, 14);
    lv_obj_set_height(imageRoutine, 28);
    lv_obj_set_x(imageRoutine, -10);
    lv_obj_set_align(imageRoutine, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(imageRoutine, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageRoutine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(imageRoutine, LV_OBJ_FLAG_CLICKABLE);
    dotRoutine = lv_obj_create(panelRoutine);
    lv_obj_set_width(dotRoutine, 6);
    lv_obj_set_height(dotRoutine, 6);
    lv_obj_set_x(dotRoutine, -30);
    lv_obj_set_y(dotRoutine, -10);
    lv_obj_set_align(dotRoutine, LV_ALIGN_RIGHT_MID);
    lv_obj_set_style_radius(dotRoutine, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(dotRoutine, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(dotRoutine, lv_color_hex(0xFF4848), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(dotRoutine, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(dotRoutine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(dotRoutine, LV_OBJ_FLAG_HIDDEN);
    labelRoutine = lv_label_create(panelRoutine);
    lv_obj_set_width(labelRoutine, 295);
    lv_obj_set_height(labelRoutine, LV_SIZE_CONTENT);
    lv_obj_set_x(labelRoutine, 14);
    lv_obj_set_align(labelRoutine, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelRoutine, textRoutineMaintenance[language]);
    lv_obj_set_style_text_color(labelRoutine, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelRoutine, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelRoutine, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(labelRoutine, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(labelRoutine, -3, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelParts = lv_obj_create(panelCare);
    lv_obj_set_width(panelParts, 348);
    lv_obj_set_height(panelParts, 60);
    lv_obj_set_style_bg_color(panelParts, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelParts, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelParts, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(panelParts, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelParts, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageParts = lv_img_create(panelParts);
    lv_img_set_src(imageParts, &ui_img_shared_14x28);
    lv_obj_set_width(imageParts, 14);
    lv_obj_set_height(imageParts, 28);
    lv_obj_set_x(imageParts, -10);
    lv_obj_set_align(imageParts, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(imageParts, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageParts, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(imageParts, LV_OBJ_FLAG_CLICKABLE);
    dotParts = lv_obj_create(panelParts);
    lv_obj_set_width(dotParts, 6);
    lv_obj_set_height(dotParts, 6);
    lv_obj_set_x(dotParts, -30);
    lv_obj_set_y(dotParts, -10);
    lv_obj_set_align(dotParts, LV_ALIGN_RIGHT_MID);
    lv_obj_set_style_radius(dotParts, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(dotParts, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(dotParts, lv_color_hex(0xFF4848), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(dotParts, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(dotParts, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(dotParts, LV_OBJ_FLAG_HIDDEN);
    labelParts = lv_label_create(panelParts);
    lv_obj_set_width(labelParts, 295);
    lv_obj_set_height(labelParts, LV_SIZE_CONTENT);
    lv_obj_set_x(labelParts, 14);
    lv_obj_set_align(labelParts, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelParts, textPrinterConsumableReplacement[language]);
    lv_obj_set_style_text_color(labelParts, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelParts, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelParts, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(labelParts, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(labelParts, -3, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelCfsParts = lv_obj_create(panelCare);
    lv_obj_set_width(panelCfsParts, 348);
    lv_obj_set_height(panelCfsParts, 60);
    lv_obj_set_style_bg_color(panelCfsParts, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelCfsParts, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelCfsParts, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(panelCfsParts, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelCfsParts, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageCfsParts = lv_img_create(panelCfsParts);
    lv_img_set_src(imageCfsParts, &ui_img_shared_14x28);
    lv_obj_set_width(imageCfsParts, 14);
    lv_obj_set_height(imageCfsParts, 28);
    lv_obj_set_x(imageCfsParts, -10);
    lv_obj_set_align(imageCfsParts, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(imageCfsParts, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageCfsParts, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(imageCfsParts, LV_OBJ_FLAG_CLICKABLE);
    dotCfsParts = lv_obj_create(panelCfsParts);
    lv_obj_set_width(dotCfsParts, 6);
    lv_obj_set_height(dotCfsParts, 6);
    lv_obj_set_x(dotCfsParts, -30);
    lv_obj_set_y(dotCfsParts, -10);
    lv_obj_set_align(dotCfsParts, LV_ALIGN_RIGHT_MID);
    lv_obj_set_style_radius(dotCfsParts, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(dotCfsParts, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(dotCfsParts, lv_color_hex(0xFF4848), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(dotCfsParts, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(dotCfsParts, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(dotCfsParts, LV_OBJ_FLAG_HIDDEN);
    labelCfsParts = lv_label_create(panelCfsParts);
    lv_obj_set_width(labelCfsParts, 295);
    lv_obj_set_height(labelCfsParts, LV_SIZE_CONTENT);
    lv_obj_set_x(labelCfsParts, 14);
    lv_obj_set_align(labelCfsParts, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelCfsParts, textCFSConsumableReplacement[language]);
    lv_obj_set_style_text_color(labelCfsParts, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelCfsParts, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelCfsParts, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(labelCfsParts, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(labelCfsParts, -3, LV_PART_MAIN | LV_STATE_DEFAULT);
    FitCareRow(labelRoutine, panelRoutine);
    FitCareRow(labelParts, panelParts);
    FitCareRow(labelCfsParts, panelCfsParts);
    PlaceCareRows();
    panelAccessories = lv_obj_create(panelMaintenance);
    lv_obj_set_width(panelAccessories, 336);
    lv_obj_set_height(panelAccessories, 406);
    lv_obj_set_x(panelAccessories, -12);
    lv_obj_set_align(panelAccessories, LV_ALIGN_RIGHT_MID);
    lv_obj_clear_flag(panelAccessories, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelAccessories, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelAccessories, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelAccessories, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelAccessories, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelAccessories, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelAccessories = lv_label_create(panelAccessories);
    lv_obj_set_width(labelAccessories, 310);
    lv_obj_set_height(labelAccessories, LV_SIZE_CONTENT);
    lv_obj_set_x(labelAccessories, 14);
    lv_obj_set_y(labelAccessories, 12);
    lv_obj_set_align(labelAccessories, LV_ALIGN_TOP_LEFT);
    lv_label_set_text(labelAccessories, textAccessories[language]);
    lv_obj_set_style_text_color(labelAccessories, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelAccessories, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelAccessories, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(labelAccessories, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelAccessoriesLine = lv_obj_create(panelAccessories);
    lv_obj_set_width(panelAccessoriesLine, 318);
    lv_obj_set_height(panelAccessoriesLine, 1);
    lv_obj_set_y(panelAccessoriesLine, 57);
    lv_obj_set_align(panelAccessoriesLine, LV_ALIGN_TOP_MID);
    lv_obj_clear_flag(panelAccessoriesLine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelAccessoriesLine, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelAccessoriesLine, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelAccessoriesLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelAccessoriesLine, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelAccessoriesLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelNozzle = lv_label_create(panelAccessories);
    lv_obj_set_width(labelNozzle, 310);
    lv_obj_set_height(labelNozzle, LV_SIZE_CONTENT);
    lv_obj_set_x(labelNozzle, 14);
    lv_obj_set_y(labelNozzle, 73);
    lv_obj_set_align(labelNozzle, LV_ALIGN_TOP_LEFT);
    lv_label_set_text(labelNozzle, textNozzle[language]);
    lv_obj_set_style_text_color(labelNozzle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNozzle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNozzle, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(labelNozzle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelNozzleMaterial = lv_label_create(panelAccessories);
    lv_obj_set_width(labelNozzleMaterial, 188);
    lv_obj_set_height(labelNozzleMaterial, LV_SIZE_CONTENT);
    lv_obj_set_x(labelNozzleMaterial, 14);
    lv_obj_set_y(labelNozzleMaterial, 111);
    lv_obj_set_align(labelNozzleMaterial, LV_ALIGN_TOP_LEFT);
    lv_label_set_text(labelNozzleMaterial, textHardenedSteel[language]);
    lv_obj_set_style_bg_color(labelNozzleMaterial, lv_color_hex(0x28292D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(labelNozzleMaterial, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelNozzleMaterial, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNozzleMaterial, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNozzleMaterial, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(labelNozzleMaterial, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(labelNozzleMaterial, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(labelNozzleMaterial, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(labelNozzleMaterial, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(labelNozzleMaterial, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    char diameters[40] = {0};
    int count = 4;
    sprintf(diameters, "%.1fmm", nozzleDiameters[0]);
    for (int i = 1; i < count; i++)
        snprintf(&diameters[strlen(diameters)], sizeof(diameters) - strlen(diameters), "\n%.1fmm", nozzleDiameters[i]);
    dropdownNozzle = lv_dropdown_create(panelAccessories);
    lv_dropdown_set_options(dropdownNozzle, diameters);
    lv_obj_set_width(dropdownNozzle, 120);
    lv_obj_set_height(dropdownNozzle, 52);
    lv_obj_align(dropdownNozzle, LV_ALIGN_TOP_RIGHT, -6, 111);
    lv_obj_add_flag(dropdownNozzle, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_text_color(dropdownNozzle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(dropdownNozzle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(dropdownNozzle, LV_TEXT_ALIGN_AUTO, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(dropdownNozzle, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(dropdownNozzle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(dropdownNozzle, lv_color_hex(0x28292D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(dropdownNozzle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(dropdownNozzle, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(dropdownNozzle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(dropdownNozzle, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(dropdownNozzle, lv_color_hex(0xFFFFFF), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(dropdownNozzle, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(dropdownNozzle, lv_font25.font, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_clear_flag(dropdownNozzle, LV_OBJ_FLAG_SCROLLABLE);
    lv_dropdown_set_symbol(dropdownNozzle, &ui_img_shared_21x18);
    lv_obj_set_style_pad_left(dropdownNozzle, 3, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(dropdownNozzle, 3, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(dropdownNozzle, 3, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_dropdown_set_selected(dropdownNozzle, 1);
    lv_obj_add_event_cb(dropdownNozzle, ui_event_dropdownNozzle, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelRoutine, ui_event_panelRoutine, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelParts, ui_event_panelParts, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelCfsParts, ui_event_panelCfsParts, LV_EVENT_ALL, NULL);
    lv_obj_add_flag(panelErrors, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(panelLogs, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(panelMaintenance, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_img_opa(imageErrorsLeft, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_opa(imageErrorsRight, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_opa(imageLogsLeft, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_opa(imageLogsRight, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_opa(imageMaintenanceLeft, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_opa(imageMaintenanceRight, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    ShowTab(0);
}

static void textarea_event_handler(lv_event_t *e)
{
    lv_obj_t *target = lv_event_get_target(e);
    _lv_log_add(4, "k1_horizontal_ui/ui_Screen_CustomerService.c", 1747, __func__,
                "Enter was pressed. The current text is: %s", lv_textarea_get_text(target));
    int code = atoi(lv_textarea_get_text(target));
    ErrorInfo errorInfo = GetErrorInfo(code, "");
    if (strlen(errorInfo.text) != 0)
        EnterErrorMsgbox(code, 0, "");
}

static void ui_event_codeKeys(lv_event_t *e)
{
    lv_obj_t *target = lv_event_get_target(e);
    lv_obj_t *input = lv_event_get_user_data(e);
    const char *btnText = lv_btnmatrix_get_btn_text(target, lv_btnmatrix_get_selected_btn(target));
    if (strcmp(btnText, LV_SYMBOL_BACKSPACE) == 0) {
        lv_textarea_del_char(input);
    } else if (strcmp(btnText, LV_SYMBOL_NEW_LINE) == 0) {
        lv_event_send(input, LV_EVENT_READY, NULL);
    } else {
        lv_textarea_add_text(input, btnText);
    }
}

static void ui_event_codeClear(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *input = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED)
        lv_textarea_set_text(input, "");
}

static void ui_event_codeBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *panel = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        lv_obj_add_flag(panel, LV_OBJ_FLAG_HIDDEN);
        lv_event_send(tabSupport, LV_EVENT_CLICKED, NULL);
    }
}

void CustomerServiceLoad(void)
{
    lv_disp_load_scr(ui_Screen_CustomerService);
}

static void GoHome(lv_event_t *e)
{
    LV_UNUSED(e);
    ChangePage(PAGE_PRINT_HOME);
}

static void GoToFiles(lv_event_t *e)
{
    LV_UNUSED(e);
    ChangePage(PAGE_FILE_MANAGE);
}

static void GoToSettings(lv_event_t *e)
{
    LV_UNUSED(e);
    ChangePage(PAGE_SETTINGS);
}

static void GoToAxisMove(lv_event_t *e)
{
    LV_UNUSED(e);
    ChangePage(PAGE_AXIS_MOVE);
}

void CustomerServiceShowLanguage(void)
{
    unsigned char language = GetLanguage();
    isLinkStale = true;
    if (labelSupport != NULL) {
        if (strcmp(GetSystemConfig().modelStr, "Z2") == 0 || strcmp(GetSystemConfig().modelStr, "GS-04") == 0) {
            lv_label_set_text(labelSupport, textSupport[language]);
        } else {
            lv_label_set_text(labelSupport, textWiki[language]);
        }
        FitLabel(labelSupport, lv_font25.font, 0, 0, 160, 0);
        lv_obj_update_layout(tabSupport);
        FitButton(tabSupport, labelSupport, 0, 0, 110, 45);
    }
    if (labelScan != NULL) {
        if (strcmp(GetSystemConfig().modelStr, "Z2") == 0 || strcmp(GetSystemConfig().modelStr, "GS-04") == 0) {
            lv_label_set_text(labelScan, textScanToContactCustomerService[language]);
        } else {
            lv_label_set_text(labelScan, textScanToViewWiki[language]);
        }
    }
    if (labelLogs != NULL) {
        lv_label_set_text(labelLogs, textLogs[language]);
        FitLabel(labelLogs, lv_font25.font, 0, 0, 300, 0);
        lv_obj_update_layout(tabLogs);
        FitButton(tabLogs, labelLogs, 0, 0, 145, 45);
    }
    if (labelErrors != NULL) {
        lv_label_set_text(labelErrors, textPrompt[language]);
        FitLabel(labelErrors, lv_font25.font, 0, 0, 300, 0);
        lv_obj_update_layout(tabErrors);
        FitButton(tabErrors, labelErrors, 0, 0, 120, 45);
    }
    if (labelMaintenance != NULL) {
        lv_label_set_text(labelMaintenance, textMaintenance[language]);
        FitLabel(labelMaintenance, lv_font25.font, 0, 0, 300, 0);
        lv_obj_update_layout(tabMaintenance);
        FitButton(tabMaintenance, labelMaintenance, 3, 0, 160, 45);
        if (dotMaintenance != NULL)
            lv_obj_align_to(dotMaintenance, labelMaintenance, LV_ALIGN_OUT_RIGHT_TOP, 1, 0);
    }
    if (labelErrorCode != NULL) {
        if (language == 3 || language == 7) {
            lv_obj_set_style_text_letter_space(labelErrorCode, -1, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text(labelErrorCode, textErrorCode[language]);
        } else {
            lv_obj_set_style_text_letter_space(labelErrorCode, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text(labelErrorCode, textErrorCode[language]);
        }
    }
    if (labelErrorTime != NULL) {
        if (language == 3 || language == 7) {
            lv_obj_set_style_text_letter_space(labelErrorTime, -1, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text(labelErrorTime, textTimeOfOccurrence[language]);
        } else {
            lv_obj_set_style_text_letter_space(labelErrorTime, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text(labelErrorTime, textTimeOfOccurrence[language]);
        }
    }
    if (labelErrorSolution != NULL) {
        if (language == 3 || language == 7) {
            lv_obj_set_style_text_letter_space(labelErrorSolution, -1, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text(labelErrorSolution, textSolution[language]);
        } else {
            lv_obj_set_style_text_letter_space(labelErrorSolution, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text(labelErrorSolution, textSolution[language]);
        }
    }
    if (labelNoErrors != NULL)
        lv_label_set_text(labelNoErrors, textNothingHere_1[language]);
    if (labelSelectWay != NULL)
        lv_label_set_text(labelSelectWay, textPleaseSelectAReportingMethod[language]);
    if (labelUploadLog != NULL)
        lv_label_set_text(labelUploadLog, textErrorReporting[language]);
    if (labelSaveLog != NULL)
        lv_label_set_text(labelSaveLog, textSaveTheLogToAUSB[language]);
    if (labelCare != NULL)
        lv_label_set_text(labelCare, textPrinterAndCFS[language]);
    if (labelRoutine != NULL) {
        lv_label_set_text(labelRoutine, textRoutineMaintenance[language]);
        FitCareRow(labelRoutine, panelRoutine);
    }
    if (labelParts != NULL) {
        lv_label_set_text(labelParts, textPrinterConsumableReplacement[language]);
        FitCareRow(labelParts, panelParts);
    }
    if (labelCfsParts != NULL) {
        lv_label_set_text(labelCfsParts, textCFSConsumableReplacement[language]);
        FitCareRow(labelCfsParts, panelCfsParts);
    }
    PlaceCareRows();
    if (labelAccessories != NULL)
        lv_label_set_text(labelAccessories, textAccessories[language]);
    if (labelNozzle != NULL)
        lv_label_set_text(labelNozzle, textNozzle[language]);
    if (labelNozzleMaterial != NULL)
        lv_label_set_text(labelNozzleMaterial, textHardenedSteel[language]);
}

void CustomerServiceShowUpload(int state, int percent, const char *serial)
{
    ShowUpload(state, percent, serial);
}

void ShowFaultHistory(bool openOnly, lv_obj_t *list)
{
    if (list == NULL)
        return;
    int rows = 0;
    if (access(FileManagerGetFaultCodeInfoPath(), F_OK) == 0) {
        int count = 0;
        json_object *root = json_object_from_file(FileManagerGetFaultCodeInfoPath());
        if (root != NULL) {
            json_object *faults = json_object_object_get(root, "list");
            count = json_object_array_length(faults);
            logcImpl(1, "k1_horizontal_ui/ui_Screen_CustomerService.c:2009", "fault code Size = %d", count);
            int openErrors = CountOpenErrors();
            int shown = 0;
            for (int i = 0; i < count; i++) {
                json_object *item = json_object_array_get_idx(faults, i);
                time_t seconds = json_object_get_int64(json_object_object_get(item, "time"));
                struct tm *tm = localtime(&seconds);
                char time[1024] = {0};
                snprintf(time, sizeof(time), "%d/%02d/%02d %02d:%02d:%02d", tm->tm_year + 1900, tm->tm_mon + 1,
                         tm->tm_mday, tm->tm_hour, tm->tm_min, tm->tm_sec);
                const char *code = json_object_get_string(json_object_object_get(item, "code"));
                bool processed = false;
                json_object *isProcessed = json_object_object_get(item, "isProcessed");
                if (isProcessed != NULL)
                    processed = json_object_get_boolean(isProcessed) != 0;
                if (processed && openOnly)
                    continue;
                int error = json_object_get_int(json_object_object_get(item, "error"));
                ErrorInfo info = GetErrorInfo(atoi(code),
                                              json_object_get_string(json_object_object_get(item, "value")));
                if (openOnly) {
                    if (openErrors <= shown++ || false) /* stock's jump shows a second half without effect */
                        break;
                    rows++;
                    CreateFaultCard(list, info, time, textViewAll[GetLanguage()], error);
                } else {
                    rows++;
                    CreateFaultRow(list, info, time, textViewAll[GetLanguage()], error);
                }
            }
            json_object_put(root);
        } else {
            logcImpl(2, "k1_horizontal_ui/ui_Screen_CustomerService.c:2068", "read json object fail\n");
        }
    } else {
        logcImpl(2, "k1_horizontal_ui/ui_Screen_CustomerService.c:2072", "json file not exist.");
    }
    if (rows == 0 && openOnly)
        lv_obj_add_flag(list, LV_OBJ_FLAG_HIDDEN);
}

void ShowLogCompressed(int percent)
{
    logcImpl(1, "k1_horizontal_ui/ui_Screen_CustomerService.c:2087", "refresh the compressed log ,process is %d.",
             percent);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_CustomerService.c:2089",
             "------start uploadlg %d, start_selftest_upload %d, startexprotlogtolocal %d, uploadlog_flag %d",
             isUploadingFromQuestion, startSelftestUpload, startExportLogToLocal, isUploading);
    if (!(isUploadingFromQuestion || startSelftestUpload || startExportLogToLocal || isUploading))
        return;
    if (percent > 0) {
        char text[100] = {0};
        snprintf(text, sizeof(text), "%s : %d%%", textCompressing[GetLanguage()], percent);
        if (percent > 99) {
            if (isCompressShown)
                CancelMsgbox();
            isCompressShown = false;
        } else {
            isCompressShown = true;
            ShowMsgbox(text, NULL, 0, lv_scr_act());
        }
    } else {
        ShowMsgbox(textCompressing[GetLanguage()], NULL, 0, lv_scr_act());
        isCompressShown = true;
    }
}

static void ui_event_buttonCancel(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    lv_obj_t *shade = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        isUploading = false;
        isUploadingFromQuestion = false;
        if (strcmp(lv_label_get_text(lv_obj_get_child(target, 0)), textCancel_1[GetLanguage()]) == 0) {
            char command[] = "2stop";
            SetPrinterItem(UI_SET_USER_EXPORT_LOG, strlen(command), command);
        }
        if (shade != NULL)
            lv_obj_add_flag(shade, LV_OBJ_FLAG_HIDDEN);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_CustomerService.c:2135", "----- ui_event_MsgboxBtn");
        ShowSideBar();
    }
}

static void ui_event_logButton(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    const char *choice = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        switch (atoi(choice)) {
        case 2:
            UploadLog();
            break;
        case 3:
            ChangePage(PAGE_EXPORT_LOG);
            break;
        default:
            break;
        }
    }
}

static void UploadLog(void)
{
    if (uiStart.agreePrivacy == 0) {
        int language = GetLanguage();
        ShowPrivacyMsgbox(textYourConsentToThePrivacyPolicy[language], textReconsider[language], textAgree[language],
                          NULL, NULL);
        return;
    }
    if (!IsPrintIdle()) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_CustomerService.c:2165",
                 "can't upload log, because the print_state:%d ", systemState.printState);
        ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
        return;
    }
    if (systemState.hasUser == 1) {
        if (wifiState == '1' || wiredState == '1') {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_CustomerService.c:2173", "start upload log");
            isUploading = true;
            SetPrinterItem(UI_SET_USER_EXPORT_LOG, 2, "2");
        } else {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_CustomerService.c:2179", "don't have network");
            ShowMsgbox(textYouNeedToConnectToThe[GetLanguage()], NULL, 1000, lv_layer_top());
        }
        return;
    }
    logcImpl(1, "k1_horizontal_ui/ui_Screen_CustomerService.c:2185", "don't have cxyuserinfo");
    ShowMsgbox(textYouNeedToBindTheCreality[GetLanguage()], NULL, 1000, lv_layer_top());
}

static void ShowUpload(int state, int percent, const char *serial)
{
    LV_UNUSED(serial);
    if (!(isUploading || isUploadingFromQuestion))
        return;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_CustomerService.c:2213", "refresh the upload log ,state is %d.", percent);
    lv_obj_clear_flag(panelUploadShade, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(labelCancel, textCancel_1[GetLanguage()]);
    switch (state) {
    case 0:
        ShowLogCompressed(100);
        if (percent > 0) {
            char percentText[8] = {0};
            snprintf(percentText, sizeof(percentText), "%d%%", percent);
            lv_label_set_text(labelUploadState, textUploading[GetLanguage()]);
            lv_label_set_text(labelUploadPercent, percentText);
        } else {
            lv_label_set_text(labelUploadState, textUploading[GetLanguage()]);
        }
        HideSideBar();
        break;
    case 1: {
        lv_label_set_text(labelUploadState, textUploadSuccessful[GetLanguage()]);
        lv_label_set_text(labelCancel, textOK_2[GetLanguage()]);
        isUploading = false;
        isUploadingFromQuestion = false;
        lv_obj_add_flag(panelUploadShade, LV_OBJ_FLAG_HIDDEN);
        char sn[100] = {0};
        const char *productionSerial = NULL;
        json_object *root = json_object_from_file(FileManagerGetMachineProductionInfoPath());
        if (root == NULL)
            logcImpl(2, "k1_horizontal_ui/ui_Screen_CustomerService.c:2248", "no production info\n");
        json_object *productionSn = json_object_object_get(root, "productionSn");
        if (productionSn != NULL && json_object_is_type(productionSn, json_type_string))
            productionSerial = json_object_get_string(productionSn);
        json_object_put(root);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_CustomerService.c:2258", "production sn = %s\n", productionSerial);
        SystemConfig systemConfig = GetSystemConfig();
        if (productionSerial == NULL) {
            snprintf(sn, sizeof(sn), "%s%s", "DN:", systemConfig.dn);
        } else {
            snprintf(sn, sizeof(sn), "%s%s", textSN[GetLanguage()], productionSerial);
        }
        struct timeval now;
        gettimeofday(&now, NULL);
        struct tm *tm = localtime(&now.tv_sec);
        char time[100] = {0};
        snprintf(time, sizeof(time), "%s%d/%d/%02d %02d:%02d", textUploadingTime[GetLanguage()], tm->tm_year + 1900,
                 tm->tm_mon + 1, tm->tm_mday, tm->tm_hour, tm->tm_min);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_CustomerService.c:2274", "TimePath = %s", time);
        char link[256] = {0};
        if (uiStart.serverOption == 1) {
            snprintf(link, sizeof(link), "%s", "https://www.crealitycloud.cn/flowprint/tickets/choose-ticket");
        } else {
            snprintf(link, sizeof(link), "%s", "https://www.crealitycloud.com/flowprint/tickets/choose-ticket");
        }
        ShowFaultReported(textUploadSuccessful[GetLanguage()], sn, time, link);
        break;
    }
    case 2:
        HideSideBar();
        lv_label_set_text(labelUploadState, textUploadFailed_2[GetLanguage()]);
        lv_label_set_text(labelCancel, textOK_2[GetLanguage()]);
        if (labelUploadPercent != NULL)
            lv_label_set_text(labelUploadPercent, "");
        isUploading = false;
        isUploadingFromQuestion = false;
        break;
    }
}

void CustomerServiceOpenLogs(void)
{
    ChangePage(PAGE_CUSTOMER_SERVICE);
    lv_event_send(tabLogs, LV_EVENT_CLICKED, NULL);
}

static void ShowTab(int tab)
{
    chosenTab = tab;
    if (shownPanel != NULL)
        lv_obj_add_flag(shownPanel, LV_OBJ_FLAG_HIDDEN);
    if (shownTab != NULL)
        lv_obj_set_style_bg_color(shownTab, lv_color_hex(0x121212), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (shownLeft != NULL)
        lv_obj_set_style_img_opa(shownLeft, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (shownRight != NULL)
        lv_obj_set_style_img_opa(shownRight, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (shownLabel != NULL)
        lv_obj_set_style_text_color(shownLabel, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    switch (tab) {
    case 1:
        shownPanel = panelErrors;
        shownTab = tabErrors;
        shownLabel = labelErrors;
        shownLeft = imageErrorsLeft;
        shownRight = imageErrorsRight;
        break;
    case 2:
        shownPanel = panelLogs;
        shownTab = tabLogs;
        shownLabel = labelLogs;
        shownLeft = imageLogsLeft;
        shownRight = imageLogsRight;
        break;
    case 3:
        shownPanel = panelMaintenance;
        shownTab = tabMaintenance;
        shownLabel = labelMaintenance;
        shownLeft = imageMaintenanceLeft;
        shownRight = imageMaintenanceRight;
        break;
    default:
        shownPanel = panelSupport;
        shownTab = tabSupport;
        shownLabel = labelSupport;
        shownLeft = imageSupportLeft;
        shownRight = imageSupportRight;
        break;
    }
    if (shownPanel != NULL)
        lv_obj_clear_flag(shownPanel, LV_OBJ_FLAG_HIDDEN);
    if (shownTab != NULL)
        lv_obj_set_style_bg_color(shownTab, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (shownLeft != NULL)
        lv_obj_set_style_img_opa(shownLeft, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (shownRight != NULL)
        lv_obj_set_style_img_opa(shownRight, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (shownLabel != NULL)
        lv_obj_set_style_text_color(shownLabel, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
}

static void PlaceCareRows(void)
{
    if (panelRoutine != NULL && panelParts != NULL)
        lv_obj_align_to(panelParts, panelRoutine, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 15);
    if (panelCfsParts != NULL && panelParts != NULL) {
        lv_obj_update_layout(panelParts);
        lv_obj_align_to(panelCfsParts, panelParts, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 15);
    }
}

static void FitCareRow(const lv_obj_t *label, lv_obj_t *row)
{
    if (label == NULL || row == NULL)
        return;
    signed char gap = 3;
    lv_obj_update_layout(label);
    lv_coord_t height = lv_obj_get_height(label);
    lv_obj_set_height(row, gap * 2 + height);
    lv_obj_update_layout(row);
}

static void ui_event_dropdownNozzle(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_VALUE_CHANGED) {
        PlayTouchTone(1);
        unsigned short selected = lv_dropdown_get_selected(dropdownNozzle);
        lv_dropdown_set_selected(dropdownNozzle, nozzleIndex);
        if (!IsNotPrinting()) {
            ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        int count = 4;
        if (count <= selected)
            return;
        CmdSetNozzleDiameter(nozzleDiameters[selected]);
        nozzleIndex = selected;
    }
    if (code == LV_EVENT_READY) {
        if (isNozzleListStyled != 0)
            return;
        lv_obj_t *list = lv_dropdown_get_list(target);
        if (list == NULL)
            return;
        isNozzleListStyled++;
        if (styleSelected.prop_cnt > 1) {
            lv_style_reset(&styleSelected);
        } else {
            lv_style_init(&styleSelected);
        }
        lv_style_set_radius(&styleSelected, 0);
        lv_style_set_bg_color(&styleSelected, lv_color_hex(0x17CC5F));
        lv_style_set_bg_grad_dir(&styleSelected, LV_GRAD_DIR_NONE);
        lv_style_set_bg_opa(&styleSelected, 255);
        lv_style_set_border_color(&styleSelected, lv_color_hex(0x17CC5F));
        lv_style_set_border_width(&styleSelected, 0);
        lv_style_set_text_color(&styleSelected, lv_color_make(255, 255, 255));
        lv_style_set_text_font(&styleSelected, lv_font25.font);
        lv_obj_add_style(list, &styleSelected, LV_PART_SELECTED | LV_STATE_FOCUSED);
        lv_obj_add_style(list, &styleSelected, LV_PART_SELECTED | LV_STATE_PRESSED);
        lv_obj_add_style(list, &styleSelected, LV_PART_SELECTED | LV_STATE_CHECKED);
        if (styleList.prop_cnt > 1) {
            lv_style_reset(&styleList);
        } else {
            lv_style_init(&styleList);
        }
        lv_style_set_radius(&styleList, 0);
        lv_style_set_bg_color(&styleList, lv_color_make(60, 62, 66));
        lv_style_set_bg_grad_color(&styleList, lv_color_make(60, 62, 66));
        lv_style_set_bg_grad_dir(&styleList, LV_GRAD_DIR_VER);
        lv_style_set_bg_opa(&styleList, 255);
        lv_style_set_border_color(&styleList, lv_color_make(225, 230, 238));
        lv_style_set_border_width(&styleList, 0);
        lv_style_set_text_color(&styleList, lv_color_make(255, 255, 255));
        lv_style_set_text_font(&styleList, lv_font25.font);
        lv_style_set_max_height(&styleList, 200);
        lv_obj_add_style(list, &styleList, LV_PART_MAIN | LV_STATE_DEFAULT);
        if (styleScrollbar.prop_cnt > 1) {
            lv_style_reset(&styleScrollbar);
        } else {
            lv_style_init(&styleScrollbar);
        }
        lv_style_set_radius(&styleScrollbar, 3);
        lv_style_set_bg_grad_color(&styleScrollbar, lv_color_make(255, 255, 255));
        lv_style_set_bg_grad_dir(&styleScrollbar, LV_GRAD_DIR_VER);
        lv_style_set_bg_opa(&styleScrollbar, 0);
        lv_obj_add_style(list, &styleScrollbar, LV_PART_SCROLLBAR | LV_STATE_DEFAULT);
    }
}

static void ui_event_panelRoutine(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        ChangePage(PAGE_DAILY_MAINTENANCE);
    }
}

static void ui_event_panelParts(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        ChangePage(PAGE_CONSUMABLE_PARTS);
    }
}

static void ui_event_panelCfsParts(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        ChangePage(PAGE_CFS_CONSUMABLE_PARTS);
    }
}

static void CreateTip(void)
{
    lv_obj_t *shade = lv_obj_create(lv_scr_act());
    if (shade == NULL)
        return;
    lv_obj_set_width(shade, 800);
    lv_obj_set_height(shade, 480);
    lv_obj_align(shade, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_set_style_radius(shade, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(shade, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(shade, 204, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(shade, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(shade, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *dialog = lv_obj_create(shade);
    if (dialog == NULL) {
        lv_obj_del(shade);
    } else {
        lv_obj_set_width(dialog, 418);
        lv_obj_set_height(dialog, 429);
        lv_obj_align(dialog, LV_ALIGN_TOP_MID, 0, 26);
        lv_obj_set_style_radius(dialog, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(dialog, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(dialog, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(dialog, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *title = lv_label_create(dialog);
        if (title == NULL) {
            lv_obj_del(shade);
        } else {
            lv_obj_set_width(title, 388);
            lv_obj_set_height(title, 60);
            lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 20);
            lv_label_set_text(title, "");
            lv_obj_set_style_text_color(title, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_font(title, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_t *qrcode = lv_qrcode_create(dialog, 180, lv_color_hex(0xFFFFFF), lv_color_hex(0x2D2E31));
            if (qrcode == NULL) {
                lv_obj_del(shade);
            } else {
                lv_obj_set_width(qrcode, 180);
                lv_obj_set_height(qrcode, 180);
                lv_obj_align(qrcode, LV_ALIGN_TOP_MID, 0, 87);
                lv_obj_t *scan = lv_label_create(dialog);
                if (scan == NULL) {
                    lv_obj_del(shade);
                } else {
                    lv_obj_set_width(scan, 349);
                    lv_obj_set_height(scan, 70);
                    lv_obj_align_to(scan, qrcode, LV_ALIGN_OUT_BOTTOM_MID, 0, 15);
                    lv_label_set_text(scan, textScanToViewTutorial[GetLanguage()]);
                    lv_obj_set_style_text_color(scan, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_text_font(scan, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_text_align(scan, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_t *done = lv_btn_create(dialog);
                    if (done == NULL) {
                        lv_obj_del(shade);
                    } else {
                        lv_obj_set_width(done, 160);
                        lv_obj_set_height(done, 60);
                        lv_obj_align(done, LV_ALIGN_TOP_RIGHT, -25, 345);
                        lv_obj_set_style_radius(done, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
                        lv_obj_set_style_bg_color(done, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
                        lv_obj_set_style_bg_opa(done, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
                        lv_obj_set_style_shadow_width(done, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
                        lv_obj_set_style_shadow_spread(done, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
                        lv_obj_set_style_pad_all(done, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
                        lv_obj_t *doneLabel = lv_label_create(done);
                        if (doneLabel == NULL) {
                            lv_obj_del(shade);
                        } else {
                            lv_obj_set_width(doneLabel, lv_pct(98));
                            lv_obj_set_height(doneLabel, LV_SIZE_CONTENT);
                            lv_obj_set_align(doneLabel, LV_ALIGN_CENTER);
                            lv_label_set_text(doneLabel, textAlreadyDone[GetLanguage()]);
                            lv_obj_set_style_text_color(doneLabel, lv_color_hex(0xFFFFFF),
                                                        LV_PART_MAIN | LV_STATE_DEFAULT);
                            lv_obj_set_style_text_opa(doneLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
                            lv_obj_set_style_text_font(doneLabel, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
                            lv_obj_set_style_text_line_space(doneLabel, -2, LV_PART_MAIN | LV_STATE_DEFAULT);
                            lv_obj_set_style_text_align(doneLabel, LV_TEXT_ALIGN_CENTER,
                                                        LV_PART_MAIN | LV_STATE_DEFAULT);
                            lv_obj_t *later = lv_btn_create(dialog);
                            if (later == NULL) {
                                lv_obj_del(shade);
                            } else {
                                lv_obj_set_width(later, 160);
                                lv_obj_set_height(later, 60);
                                lv_obj_align(later, LV_ALIGN_TOP_LEFT, 25, 345);
                                lv_obj_set_style_radius(later, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
                                lv_obj_set_style_bg_color(later, lv_color_hex(0x17CC5F),
                                                          LV_PART_MAIN | LV_STATE_DEFAULT);
                                lv_obj_set_style_bg_opa(later, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
                                lv_obj_set_style_shadow_width(later, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
                                lv_obj_set_style_shadow_spread(later, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
                                lv_obj_set_style_pad_all(later, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
                                lv_obj_t *laterLabel = lv_label_create(later);
                                if (laterLabel == NULL) {
                                    lv_obj_del(shade);
                                } else {
                                    lv_obj_set_width(laterLabel, lv_pct(98));
                                    lv_obj_set_height(laterLabel, LV_SIZE_CONTENT);
                                    lv_obj_set_align(laterLabel, LV_ALIGN_CENTER);
                                    lv_label_set_text(laterLabel, textNotNow_2[GetLanguage()]);
                                    lv_obj_set_style_text_color(laterLabel, lv_color_hex(0xFFFFFF),
                                                                LV_PART_MAIN | LV_STATE_DEFAULT);
                                    lv_obj_set_style_text_opa(laterLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
                                    lv_obj_set_style_text_font(laterLabel, lv_font25.font,
                                                               LV_PART_MAIN | LV_STATE_DEFAULT);
                                    lv_obj_set_style_text_line_space(laterLabel, -2, LV_PART_MAIN | LV_STATE_DEFAULT);
                                    lv_obj_set_style_text_align(laterLabel, LV_TEXT_ALIGN_CENTER,
                                                                LV_PART_MAIN | LV_STATE_DEFAULT);
                                    tipShade = shade;
                                    tipTitle = title;
                                    tipQrcode = qrcode;
                                    tipScan = scan;
                                    tipLaterButton = later;
                                    tipLater = laterLabel;
                                    tipDoneButton = done;
                                    tipDone = doneLabel;
                                    lv_obj_add_flag(tipShade, LV_OBJ_FLAG_HIDDEN);
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

void CloseMaintenanceTip(void)
{
    if (tipShade != NULL)
        lv_obj_add_flag(tipShade, LV_OBJ_FLAG_HIDDEN);
    if (tipQrcode != NULL)
        lv_obj_add_flag(tipQrcode, LV_OBJ_FLAG_HIDDEN);
}

void ShowMaintenanceTip(const char *title, const char *text, lv_event_cb_t done, lv_event_cb_t later)
{
    if (title == NULL || *title == '\0')
        return;
    if (text == NULL || *text == '\0')
        return;
    if (done == NULL || later == NULL)
        return;
    if (tipShade == NULL)
        CreateTip();
    HideSideBar();
    lv_obj_clear_flag(tipShade, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_parent(tipShade, lv_scr_act());
    if (tipTitle != NULL)
        lv_label_set_text(tipTitle, title);
    if (tipQrcode != NULL) {
        lv_qrcode_update(tipQrcode, text, strlen(text));
        lv_obj_clear_flag(tipQrcode, LV_OBJ_FLAG_HIDDEN);
    }
    if (tipScan != NULL)
        lv_label_set_text(tipScan, textScanToViewTutorial[GetLanguage()]);
    if (tipDoneButton != NULL) {
        if (tipDonePressed != NULL)
            lv_obj_remove_event_cb(tipDoneButton, tipDonePressed);
        lv_obj_add_event_cb(tipDoneButton, done, LV_EVENT_CLICKED, NULL);
        tipDonePressed = done;
    }
    if (tipDone != NULL)
        lv_label_set_text(tipDone, textAlreadyDone[GetLanguage()]);
    if (tipLaterButton != NULL) {
        if (tipLaterPressed != NULL)
            lv_obj_remove_event_cb(tipLaterButton, tipLaterPressed);
        lv_obj_add_event_cb(tipLaterButton, later, LV_EVENT_CLICKED, NULL);
        tipLaterPressed = later;
    }
    if (tipLater != NULL)
        lv_label_set_text(tipLater, textNotNow_2[GetLanguage()]);
}

void CustomerServiceShowRoutineDue(bool due)
{
    if (dotRoutine == NULL)
        return;
    if (due) {
        lv_obj_clear_flag(dotRoutine, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(dotRoutine, LV_OBJ_FLAG_HIDDEN);
    }
}

void CustomerServiceShowPartsDue(bool due)
{
    if (dotParts == NULL)
        return;
    if (due) {
        lv_obj_clear_flag(dotParts, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(dotParts, LV_OBJ_FLAG_HIDDEN);
    }
}

void CustomerServiceShowCfsPartsDue(bool due)
{
    if (dotCfsParts == NULL)
        return;
    if (due) {
        lv_obj_clear_flag(dotCfsParts, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(dotCfsParts, LV_OBJ_FLAG_HIDDEN);
    }
}

void CustomerServiceShowMaintenanceDue(bool due)
{
    if (dotMaintenance == NULL)
        return;
    if (due) {
        lv_obj_clear_flag(dotMaintenance, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(dotMaintenance, LV_OBJ_FLAG_HIDDEN);
    }
}

void CustomerServiceShowNozzleDiameter(float diameter)
{
    signed char found = -1;
    signed char count = 4;
    for (signed char i = 0; i < count; i++) {
        if (fabs(diameter - nozzleDiameters[i]) <= 0.001) {
            found = i;
            break;
        }
    }
    logcImpl(1, "k1_horizontal_ui/ui_Screen_CustomerService.c:2787", "----cur nozzle dia index %d", found);
    if (found < 0)
        return;
    if (dropdownNozzle != NULL) {
        lv_dropdown_set_selected(dropdownNozzle, found);
        nozzleIndex = found;
    }
}

static void ShowSupportLink(void)
{
    if (!isLinkStale)
        return;
    isLinkStale = false;
    char text[256] = {0};
    switch (deviceModel) {
    case 1003:
        if (isModel1007) {
            if (GetLanguage() == 0) {
                snprintf(text, sizeof(text),
                         "https://www.crealitycloud.cn/product/details/K1C-657a6a0390363532a53a1c68");
                break;
            }
            snprintf(text, sizeof(text), "https://www.crealitycloud.com/product/details/K1C-657a6b06dab2ad10abe7f4ff");
            break;
        }
        if (GetLanguage() == 0) {
            snprintf(text, sizeof(text), "https://www.crealitycloud.cn/product/details/644a32275abbb0be0651c9ed");
            break;
        }
        snprintf(text, sizeof(text), "https://www.crealitycloud.com/product/details/644a3313b508e0e6e4f5d884");
        break;
    case 1013:
    case 1016:
    case 1018:
        if (GetLanguage() == 0) {
            snprintf(text, sizeof(text), "https://wiki.creality.com/zh/k2-flagship-series/k2-plus");
            break;
        }
        snprintf(text, sizeof(text), "https://wiki.creality.com/en/k2-flagship-series/k2-plus");
        break;
    case 1015: {
        if (strcmp(GetSystemConfig().modelStr, "Z2") == 0) {
            snprintf(text, sizeof(text), "https://work.weixin.qq.com/u/vc6f86a40c32ec25e2?v=4.1.0.20669");
            break;
        }
        snprintf(text, sizeof(text), "https://wiki.creality.com/en/k2-flagship-series/k2");
        break;
    }
    case 1014: {
        if (strcmp(GetSystemConfig().modelStr, "GS-04") == 0) {
            snprintf(text, sizeof(text), "https://work.weixin.qq.com/u/vc6f86a40c32ec25e2?v=4.1.0.20669");
            break;
        }
        snprintf(text, sizeof(text), "https://wiki.creality.com/en/k2-flagship-series/k2-pro");
        break;
    }
    case 1017:
        snprintf(text, sizeof(text), "https://wiki.creality.com/zh/sermoon-series/sermoon-m300/user-manual");
        break;
    case 1004:
        snprintf(text, sizeof(text), "https://www.crealitycloud.com/product");
        break;
    }
    lv_qrcode_update(qrcodeSupport, text, strlen(text));
}
