/* The list of finished prints, three at a time.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_screen_PrintHistory.c (0x171c64-0x1755b0), 1:1 reference. GPLv3. */
#include "ui_screen_PrintHistory.h"

#include <stdio.h>
#include <string.h>

#include "FileManager.h"
#include "language.h"
#include "lvgl_cmd.h"
#include "lvgl_horizontal_screen_interface.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_custom_print_history_part.h"
#include "ui_screen_FileManage.h"
#include "ui_Screen_Widgets.h"

lv_obj_t *ui_screen_PrintHistory = NULL;
static short firstShown = 1;
static bool refresh = true;
static lv_obj_t *panelNavigation;
static lv_obj_t *buttonHome;
static lv_obj_t *buttonMove;
static lv_obj_t *imageFiles;
static lv_obj_t *buttonSettings;
static lv_obj_t *buttonService;
static lv_obj_t *panelTabs;
static lv_obj_t *imageLocalLeft;
static lv_obj_t *imageLocalRight;
static lv_obj_t *buttonLocal;
static lv_obj_t *labelLocal;
static lv_obj_t *imageUsbLeft;
static lv_obj_t *imageUsbRight;
static lv_obj_t *buttonUSB;
static lv_obj_t *labelUSB;
static lv_obj_t *imagePrintedLeft;
static lv_obj_t *imagePrintedRight;
static lv_obj_t *panelPrinted;
static lv_obj_t *labelPrinted;
static lv_obj_t *panelContent;
static lv_obj_t *panelList;
static lv_obj_t *panelHead;
static lv_obj_t *labelFileName;
static lv_obj_t *labelStartTime;
static lv_obj_t *labelPrintingTime;
static lv_obj_t *labelStatus;
static HistoryPart *parts[3];
static lv_obj_t *labelNothingHere;
static lv_obj_t *panelHeadLine;
static lv_obj_t *panelPageBack;
static void *unused1 __attribute__((unused));
static lv_obj_t *panelPageOn;
static void *unused2 __attribute__((unused));
static lv_obj_t *panelDelete;
static lv_obj_t *buttonSelect;
static lv_obj_t *buttonDelete;
static lv_obj_t *labelDelete;
static short fileCount;

static void HomePressed(lv_event_t *e);
static void MovePressed(lv_event_t *e);
static void SettingsPressed(lv_event_t *e);
static void ServicePressed(lv_event_t *e);
static void LocalPressed(lv_event_t *e);
static void UsbPressed(lv_event_t *e);
static void PageBackPressed(lv_event_t *e);
static void PageOnPressed(lv_event_t *e);
static void SelectPressed(lv_event_t *e);
static void DeletePressed(lv_event_t *e);
static bool IsPrintHistoryShown(void);

static void ui_event_buttonHome(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        HomePressed(e);
    }
}

static void ui_event_buttonMove(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        MovePressed(e);
    }
}

static void ui_event_buttonSettings(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        SettingsPressed(e);
    }
}

static void ui_event_buttonService(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        ServicePressed(e);
    }
}

static void ui_event_buttonLocal(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        LocalPressed(e);
    }
}

static void ui_event_buttonUSB(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        UsbPressed(e);
    }
}

static void ui_event_panelPageBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PageBackPressed(e);
    }
}

static void ui_event_panelPageOn(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PageOnPressed(e);
    }
}

static void ui_event_buttonSelect(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        SelectPressed(e);
    }
}

static void ui_event_buttonDelete(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        DeletePressed(e);
    }
}

void ui_screen_PrintHistory_screen_init(void)
{
    ui_screen_PrintHistory = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_screen_PrintHistory, LV_OBJ_FLAG_SCROLLABLE);
    unsigned char language = GetLanguage();
    panelNavigation = lv_obj_create(ui_screen_PrintHistory);
    lv_obj_set_width(panelNavigation, 80);
    lv_obj_set_height(panelNavigation, 480);
    lv_obj_clear_flag(panelNavigation, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelNavigation, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonHome = lv_btn_create(panelNavigation);
    lv_obj_set_width(buttonHome, 80);
    lv_obj_set_height(buttonHome, 96);
    lv_obj_set_x(buttonHome, -22);
    lv_obj_set_y(buttonHome, -22);
    lv_obj_add_flag(buttonHome, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonHome, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_img_src(buttonHome, &ui_img_shared_80x96_3, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonHome, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonHome, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonHome, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(buttonHome, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    buttonMove = lv_btn_create(panelNavigation);
    lv_obj_set_width(buttonMove, 80);
    lv_obj_set_height(buttonMove, 96);
    lv_obj_set_x(buttonMove, -22);
    lv_obj_set_y(buttonMove, 74);
    lv_obj_add_flag(buttonMove, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonMove, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_img_src(buttonMove, &ui_img_shared_80x96_5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonMove, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonMove, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonMove, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(buttonMove, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    imageFiles = lv_img_create(panelNavigation);
    lv_img_set_src(imageFiles, &ui_img_shared_80x96_2);
    lv_obj_set_width(imageFiles, 80);
    lv_obj_set_height(imageFiles, 96);
    lv_obj_set_x(imageFiles, -22);
    lv_obj_set_y(imageFiles, 170);
    lv_obj_add_flag(imageFiles, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageFiles, LV_OBJ_FLAG_SCROLLABLE);
    buttonSettings = lv_btn_create(panelNavigation);
    lv_obj_set_width(buttonSettings, 80);
    lv_obj_set_height(buttonSettings, 96);
    lv_obj_set_x(buttonSettings, -22);
    lv_obj_set_y(buttonSettings, 266);
    lv_obj_add_flag(buttonSettings, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonSettings, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_img_src(buttonSettings, &ui_img_shared_80x96_9, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonSettings, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonSettings, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonSettings, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(buttonSettings, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    buttonService = lv_btn_create(panelNavigation);
    lv_obj_set_width(buttonService, 80);
    lv_obj_set_height(buttonService, 96);
    lv_obj_set_x(buttonService, -22);
    lv_obj_set_y(buttonService, 362);
    lv_obj_add_flag(buttonService, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonService, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_img_src(buttonService, &ui_img_shared_80x96_7, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonService, lv_color_hex(0x4190A5), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonService, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonService, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(buttonService, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    panelTabs = lv_obj_create(ui_screen_PrintHistory);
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
    lv_obj_set_style_shadow_width(panelTabs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelTabs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_flex_flow(panelTabs, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(panelTabs, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    lv_obj_set_style_pad_column(panelTabs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageLocalLeft = lv_img_create(panelTabs);
    char text[256] = {0};
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "TilteLeftstyle.png");
    lv_img_set_src(imageLocalLeft, text);
    lv_obj_set_width(imageLocalLeft, LV_SIZE_CONTENT);
    lv_obj_set_height(imageLocalLeft, LV_SIZE_CONTENT);
    buttonLocal = lv_btn_create(panelTabs);
    lv_obj_set_width(buttonLocal, 161);
    lv_obj_set_height(buttonLocal, 46);
    lv_obj_set_style_radius(buttonLocal, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonLocal, lv_color_hex(0x121212), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonLocal, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonLocal, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelLocal = lv_label_create(buttonLocal);
    lv_obj_set_width(labelLocal, 155);
    lv_obj_set_height(labelLocal, 35);
    lv_obj_align(labelLocal, LV_ALIGN_CENTER, 0, 0);
    lv_label_set_long_mode(labelLocal, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelLocal, textLocal[language]);
    lv_obj_set_style_text_align(labelLocal, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageLocalRight = lv_img_create(panelTabs);
    char text2[256] = {0};
    snprintf(text2, sizeof(text2), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "TitleRightstyle.png");
    lv_img_set_src(imageLocalRight, text2);
    lv_obj_set_width(imageLocalRight, LV_SIZE_CONTENT);
    lv_obj_set_height(imageLocalRight, LV_SIZE_CONTENT);
    imageUsbLeft = lv_img_create(panelTabs);
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "TilteLeftstyle.png");
    lv_img_set_src(imageUsbLeft, text);
    lv_obj_set_width(imageUsbLeft, LV_SIZE_CONTENT);
    lv_obj_set_height(imageUsbLeft, LV_SIZE_CONTENT);
    buttonUSB = lv_btn_create(panelTabs);
    lv_obj_set_width(buttonUSB, 161);
    lv_obj_set_height(buttonUSB, 46);
    lv_obj_add_flag(buttonUSB, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_radius(buttonUSB, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonUSB, lv_color_hex(0x121212), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonUSB, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonUSB, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelUSB = lv_label_create(buttonUSB);
    lv_obj_set_width(labelUSB, 155);
    lv_obj_set_height(labelUSB, 35);
    lv_obj_align(labelUSB, LV_ALIGN_CENTER, 0, 0);
    lv_label_set_text(labelUSB, textUSB[language]);
    imageUsbRight = lv_img_create(panelTabs);
    memset(text2, 0, sizeof(text2));
    snprintf(text2, sizeof(text2), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "TitleRightstyle.png");
    lv_img_set_src(imageUsbRight, text2);
    lv_obj_set_width(imageUsbRight, LV_SIZE_CONTENT);
    lv_obj_set_height(imageUsbRight, LV_SIZE_CONTENT);
    imagePrintedLeft = lv_img_create(panelTabs);
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "TilteLeftstyle.png");
    lv_img_set_src(imagePrintedLeft, text);
    lv_obj_set_width(imagePrintedLeft, LV_SIZE_CONTENT);
    lv_obj_set_height(imagePrintedLeft, LV_SIZE_CONTENT);
    panelPrinted = lv_obj_create(panelTabs);
    lv_obj_set_width(panelPrinted, 161);
    lv_obj_set_height(panelPrinted, 46);
    lv_obj_add_flag(panelPrinted, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(panelPrinted, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelPrinted, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelPrinted, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(panelPrinted, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(panelPrinted, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelPrinted, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelPrinted, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelPrinted = lv_label_create(panelPrinted);
    lv_obj_set_width(labelPrinted, 155);
    lv_obj_set_height(labelPrinted, 35);
    lv_obj_align(labelPrinted, LV_ALIGN_CENTER, 0, 0);
    lv_label_set_text(labelPrinted, textPrinted[language]);
    imagePrintedRight = lv_img_create(panelTabs);
    memset(text2, 0, sizeof(text2));
    snprintf(text2, sizeof(text2), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "TitleRightstyle.png");
    lv_img_set_src(imagePrintedRight, text2);
    lv_obj_set_width(imagePrintedRight, LV_SIZE_CONTENT);
    lv_obj_set_height(imagePrintedRight, LV_SIZE_CONTENT);
    lv_obj_set_style_img_opa(imageLocalLeft, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_opa(imageLocalRight, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_opa(imageUsbLeft, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_opa(imageUsbRight, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_opa(imagePrintedLeft, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_opa(imagePrintedRight, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelContent = lv_obj_create(ui_screen_PrintHistory);
    lv_obj_set_width(panelContent, 720);
    lv_obj_set_height(panelContent, 430);
    lv_obj_set_x(panelContent, 80);
    lv_obj_set_y(panelContent, 50);
    lv_obj_clear_flag(panelContent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelContent, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelContent, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelList = lv_obj_create(panelContent);
    lv_obj_set_width(panelList, 696);
    lv_obj_set_height(panelList, 406);
    lv_obj_align(panelList, LV_ALIGN_CENTER, 0, 0);
    lv_obj_clear_flag(panelList, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelList, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelList, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelList, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_outline_color(panelList, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_outline_opa(panelList, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_outline_width(panelList, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_outline_pad(panelList, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelList, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelHead = lv_obj_create(panelList);
    lv_obj_set_width(panelHead, 696);
    lv_obj_set_height(panelHead, 50);
    lv_obj_align(panelHead, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_clear_flag(panelHead, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelHead, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelHead, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelHead, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelHead, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelHead, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelFileName = lv_label_create(panelHead);
    lv_obj_set_width(labelFileName, 247);
    lv_obj_set_height(labelFileName, LV_SIZE_CONTENT);
    lv_obj_align(labelFileName, LV_ALIGN_LEFT_MID, 0, 0);
    lv_label_set_long_mode(labelFileName, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelFileName, textFileName[language]);
    lv_obj_set_style_text_color(labelFileName, lv_color_hex(0x64707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelFileName, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelFileName, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelFileName, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_letter_space(labelFileName, -1, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelStartTime = lv_label_create(panelHead);
    lv_obj_set_width(labelStartTime, 180);
    lv_obj_set_height(labelStartTime, LV_SIZE_CONTENT);
    lv_obj_align(labelStartTime, LV_ALIGN_LEFT_MID, 280, 0);
    lv_label_set_long_mode(labelStartTime, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelStartTime, textStartTime[language]);
    lv_obj_set_style_text_color(labelStartTime, lv_color_hex(0x64707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelStartTime, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelStartTime, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelStartTime, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_letter_space(labelStartTime, -1, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelPrintingTime = lv_label_create(panelHead);
    lv_obj_set_width(labelPrintingTime, 156);
    lv_obj_set_height(labelPrintingTime, LV_SIZE_CONTENT);
    lv_obj_align(labelPrintingTime, LV_ALIGN_LEFT_MID, 446, 0);
    lv_label_set_long_mode(labelPrintingTime, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_align(labelPrintingTime, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text(labelPrintingTime, textPrintingTime[language]);
    lv_obj_set_style_text_color(labelPrintingTime, lv_color_hex(0x64707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelPrintingTime, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelPrintingTime, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_letter_space(labelPrintingTime, -1, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelStatus = lv_label_create(panelHead);
    lv_obj_set_width(labelStatus, 86);
    lv_obj_set_height(labelStatus, LV_SIZE_CONTENT);
    lv_obj_align(labelStatus, LV_ALIGN_RIGHT_MID, -10, 0);
    lv_label_set_long_mode(labelStatus, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelStatus, textStatus[language]);
    lv_obj_set_style_text_color(labelStatus, lv_color_hex(0x64707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelStatus, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelStatus, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelStatus, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_letter_space(labelStatus, -1, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelNothingHere = lv_label_create(panelList);
    lv_obj_set_width(labelNothingHere, LV_SIZE_CONTENT);
    lv_obj_set_height(labelNothingHere, 38);
    lv_obj_align(labelNothingHere, LV_ALIGN_CENTER, 0, 0);
    lv_label_set_text(labelNothingHere, textNothingHere_2[language]);
    lv_obj_add_flag(labelNothingHere, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_text_color(labelNothingHere, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNothingHere, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelNothingHere, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNothingHere, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_long_mode(labelNothingHere, LV_LABEL_LONG_SCROLL_CIRCULAR);
    panelHeadLine = lv_obj_create(panelList);
    lv_obj_set_width(panelHeadLine, 679);
    lv_obj_set_height(panelHeadLine, 1);
    lv_obj_align(panelHeadLine, LV_ALIGN_TOP_MID, 0, 53);
    lv_obj_clear_flag(panelHeadLine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_color(panelHeadLine, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelHeadLine, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelHeadLine, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    int i = 0;
    if (i <= 2) {
        parts[i++] = HistoryPartCreate(panelList, 0, 80);
    }
    if (i <= 2) {
        parts[i++] = HistoryPartCreate(panelList, 0, 186);
    }
    if (i <= 2) {
        parts[i++] = HistoryPartCreate(panelList, 0, 292);
    }
    panelPageBack = lv_obj_create(panelContent);
    lv_obj_set_width(panelPageBack, 70);
    lv_obj_set_height(panelPageBack, 70);
    lv_obj_set_x(panelPageBack, 623);
    lv_obj_set_y(panelPageBack, 252);
    lv_obj_clear_flag(panelPageBack, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelPageBack, 32, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelPageBack, lv_color_hex(0x232527), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelPageBack, 150, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelPageBack, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelPageBack, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelPageBack, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelPageBack, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(panelPageBack, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_img_src(panelPageBack, &ui_img_shared_68x68_2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_img_opa(panelPageBack, 190, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelPageOn = lv_obj_create(panelContent);
    lv_obj_set_width(panelPageOn, 70);
    lv_obj_set_height(panelPageOn, 70);
    lv_obj_set_x(panelPageOn, 623);
    lv_obj_set_y(panelPageOn, 334);
    lv_obj_clear_flag(panelPageOn, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelPageOn, 32, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelPageOn, lv_color_hex(0x232527), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelPageOn, 150, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelPageOn, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelPageOn, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelPageOn, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelPageOn, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(panelPageOn, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_img_src(panelPageOn, &ui_img_shared_68x68_1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_img_opa(panelPageOn, 190, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelDelete = lv_obj_create(panelContent);
    lv_obj_set_width(panelDelete, 130);
    lv_obj_set_height(panelDelete, 140);
    lv_obj_set_x(panelDelete, 560);
    lv_obj_set_y(panelDelete, 43);
    lv_obj_add_flag(panelDelete, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(panelDelete, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelDelete, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelDelete, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonSelect = lv_btn_create(panelDelete);
    lv_obj_set_width(buttonSelect, 130);
    lv_obj_set_height(buttonSelect, 70);
    lv_obj_set_x(buttonSelect, -22);
    lv_obj_set_y(buttonSelect, -22);
    lv_obj_add_flag(buttonSelect, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonSelect, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonSelect, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonSelect, lv_color_hex(0x494949), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonSelect, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonSelect, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonSelect, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonSelect, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    buttonDelete = lv_btn_create(panelDelete);
    lv_obj_set_width(buttonDelete, 130);
    lv_obj_set_height(buttonDelete, 70);
    lv_obj_set_x(buttonDelete, -22);
    lv_obj_set_y(buttonDelete, 48);
    lv_obj_add_flag(buttonDelete, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonDelete, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonDelete, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonDelete, lv_color_hex(0x494949), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonDelete, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonDelete, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonDelete, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonDelete, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    labelDelete = lv_label_create(buttonDelete);
    lv_obj_set_width(labelDelete, 124);
    lv_obj_set_height(labelDelete, 30);
    lv_obj_set_x(labelDelete, -18);
    lv_obj_set_y(labelDelete, 10);
    lv_label_set_long_mode(labelDelete, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelDelete, textDelete[language]);
    lv_obj_set_style_text_align(labelDelete, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelDelete, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(buttonHome, ui_event_buttonHome, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonMove, ui_event_buttonMove, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonSettings, ui_event_buttonSettings, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonService, ui_event_buttonService, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonLocal, ui_event_buttonLocal, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonUSB, ui_event_buttonUSB, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelPageBack, ui_event_panelPageBack, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelPageOn, ui_event_panelPageOn, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonSelect, ui_event_buttonSelect, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonDelete, ui_event_buttonDelete, LV_EVENT_ALL, NULL);
    for (int i = 0; i <= 2; i++) {
        if (parts[i] != NULL && parts[i]->panel != NULL) {
            lv_obj_add_flag(parts[i]->panel, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

static void AskFiles(lv_timer_t *timer)
{
    (void)timer;
    CmdListPrintedFiles();
}

void PrintHistoryLoad(void)
{
    lv_disp_load_scr(ui_screen_PrintHistory);
    if (refresh) {
        lv_timer_t *timer = lv_timer_create(AskFiles, 100, NULL);
        lv_timer_set_repeat_count(timer, 1);
        refresh = false;
    }
}

static void HomePressed(lv_event_t *e)
{
    (void)e;
    ChangePage(PAGE_PRINT_HOME);
}

static void MovePressed(lv_event_t *e)
{
    (void)e;
    ChangePage(PAGE_AXIS_MOVE);
}

static void SettingsPressed(lv_event_t *e)
{
    (void)e;
    ChangePage(PAGE_SETTINGS);
}

static void ServicePressed(lv_event_t *e)
{
    (void)e;
    ChangePage(PAGE_CUSTOMER_SERVICE);
}

static void LocalPressed(lv_event_t *e)
{
    (void)e;
    FileManageSetView(0);
    FileManageSetLocal(1);
    FileManageLoad();
}

static void UsbPressed(lv_event_t *e)
{
    (void)e;
    FileManageSetView(0);
    FileManageSetLocal(0);
    FileManageLoad();
}

static void PageBackPressed(lv_event_t *e)
{
    (void)e;
    unsigned char language = GetLanguage();
    LV_UNUSED(language);
    if (fileCount == 0) {
        ShowMsgbox(textNothingHere_2[GetLanguage()], NULL, 1000, lv_scr_act());
        return;
    }
    if (firstShown <= 1) {
        ShowMsgbox(textAlreadyOnTheFirstPage[GetLanguage()], NULL, 1000, lv_scr_act());
        return;
    }
    firstShown -= 3;
    if (firstShown <= 0) {
        firstShown = 1;
    }
    CmdGetPrintedFiles(firstShown, 3);
}

static void PageOnPressed(lv_event_t *e)
{
    (void)e;
    unsigned char language = GetLanguage();
    LV_UNUSED(language);
    if (fileCount == 0) {
        ShowMsgbox(textNothingHere_2[GetLanguage()], NULL, 1000, lv_scr_act());
        return;
    }
    if (firstShown + 2 >= fileCount) {
        ShowMsgbox(textAlreadyOnTheLastPage[GetLanguage()], NULL, 1000, lv_scr_act());
        return;
    }
    firstShown += 3;
    CmdGetPrintedFiles(firstShown, 3);
}

static void SelectPressed(lv_event_t *e)
{
    (void)e;
}

static void DeletePressed(lv_event_t *e)
{
    (void)e;
}

void PrintHistoryShowFiles(PrintedFile *files, int count)
{
    if (!IsPrintHistoryShown()) {
        return;
    }
    if (files == NULL) {
        return;
    }
    unsigned char language = GetLanguage();
    if (count == 0) {
        lv_label_set_text(labelNothingHere, textNothingHere_2[language]);
        lv_obj_clear_flag(labelNothingHere, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_label_set_text(labelNothingHere, "");
        lv_obj_add_flag(labelNothingHere, LV_OBJ_FLAG_HIDDEN);
    }
    for (int i = 0; i <= 2; i++) {
        if (parts[i] != NULL && parts[i]->panel != NULL) {
            if (i < count) {
                files[i].id = firstShown + i;
                lv_obj_clear_flag(parts[i]->panel, LV_OBJ_FLAG_HIDDEN);
                HistoryPartSetFile(parts[i], files[i].id, files[i].picture, files[i].name, files[i].time,
                                   files[i].duration, files[i].finished, files[i].fileExists);
                continue;
            }
            lv_obj_add_flag(parts[i]->panel, LV_OBJ_FLAG_HIDDEN);
            continue;
        } else {
            continue;
        }
    }
}

void PrintHistoryShowCount(int count)
{
    if (!IsPrintHistoryShown()) {
        return;
    }
    if (count == 0) {
        fileCount = 0;
        firstShown = 1;
        for (int i = 0; i <= 2; i++) {
            lv_obj_add_flag(parts[i]->panel, LV_OBJ_FLAG_HIDDEN);
        }
        lv_label_set_text(labelNothingHere, textNothingHere_2[GetLanguage()]);
        lv_obj_clear_flag(labelNothingHere, LV_OBJ_FLAG_HIDDEN);
    } else {
        firstShown = 1;
        fileCount = count;
        CmdGetPrintedFiles(1, 3);
    }
}

void PrintHistorySetRefresh(void)
{
    refresh = true;
}

void PrintHistoryShowLanguage(void)
{
    unsigned char language = GetLanguage();
    if (labelLocal != NULL) {
        lv_label_set_text(labelLocal, textLocal[language]);
        FitLabel(labelLocal, lv_font25.font, 0, 0, 360, 0);
        lv_obj_update_layout(buttonLocal);
        FitButton(buttonLocal, labelLocal, 5, 0, 146, 46);
    }
    if (labelUSB != NULL) {
        lv_label_set_text(labelUSB, textUSB[language]);
        FitLabel(labelUSB, lv_font25.font, 0, 0, 360, 0);
        lv_obj_update_layout(buttonUSB);
        FitButton(buttonUSB, labelUSB, 5, 0, 146, 46);
    }
    if (labelPrinted != NULL) {
        lv_label_set_text(labelPrinted, textPrinted[language]);
        FitLabel(labelPrinted, lv_font25.font, 0, 0, 360, 0);
        lv_obj_update_layout(panelPrinted);
        FitButton(panelPrinted, labelPrinted, 5, 0, 146, 46);
    }
    lv_font_t *font = lv_font24.font;
    if (language == 8) {
        font = lv_font22.font;
    }
    if (labelFileName != NULL) {
        lv_obj_set_style_text_font(labelFileName, font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text(labelFileName, textFileName[language]);
    }
    if (labelStartTime != NULL) {
        lv_obj_set_style_text_font(labelStartTime, font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text(labelStartTime, textStartTime[language]);
    }
    if (labelPrintingTime != NULL) {
        lv_obj_set_style_text_font(labelPrintingTime, font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text(labelPrintingTime, textPrintingTime[language]);
    }
    if (labelStatus != NULL) {
        lv_obj_set_style_text_font(labelStatus, font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text(labelStatus, textStatus[language]);
    }
    if (labelDelete != NULL) {
        lv_label_set_text(labelDelete, textDelete[language]);
    }
    for (signed char i = 0; i <= 2; i++) {
        HistoryPartShowLanguage(parts[i]);
    }
}

static bool IsPrintHistoryShown(void)
{
    return lv_scr_act() == ui_screen_PrintHistory;
}
