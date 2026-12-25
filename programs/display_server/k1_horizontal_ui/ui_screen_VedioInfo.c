/* One video.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_screen_VedioInfo.c (0x189178-0x18cec4), 1:1 reference. GPLv3. */
#include "ui_screen_VedioInfo.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "commu_thread.h"
#include "custom.h"
#include "language.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_Screen_Widgets.h"

lv_obj_t *ui_screen_VedioInfo;
static lv_timer_t *timerExport;
static lv_obj_t *panelNavigation;
static lv_obj_t *imageHome;
static lv_obj_t *imageAxisMove;
static lv_obj_t *imageFiles;
static lv_obj_t *imageSettings;
static lv_obj_t *imageService;
static lv_obj_t *panelBody;
static lv_obj_t *panelContent;
static lv_obj_t *panelTitle;
static lv_obj_t *labelDetails;
static lv_obj_t *panelPicture;
static lv_obj_t *imagePicture;
static lv_obj_t *labelFileName;
static lv_obj_t *labelDate;
static lv_obj_t *labelLength;
static lv_obj_t *labelCameraPosition;
static lv_obj_t *labelColon;
static lv_obj_t *labelIntervalTitle;
static lv_obj_t *labelFrameRateTitle;
static lv_obj_t *labelNameValue;
static lv_obj_t *labelDateValue;
static lv_obj_t *labelLengthValue;
static lv_obj_t *labelCameraPositionValue;
static lv_obj_t *labelInterval;
static lv_obj_t *labelFrameRate;
static lv_obj_t *buttonBack;
static lv_obj_t *labelBack;
static lv_obj_t *buttonExport;
static lv_obj_t *labelExport;
static lv_obj_t *buttonUpload;
static lv_obj_t *labelUpload;
static unsigned short videoId;

static void VideoInfoAlign(void);

static void ui_event_buttonBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        ChangePage(PAGE_CAMERA_LIST);
        CmdListVideos();
    }
}

static void ui_event_buttonExport(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        if (!IsPrintIdle()) {
            logcImpl(1, "k1_horizontal_ui/ui_screen_VedioInfo.c:95", "can't upload log, because the print_state:%d ",
                     systemState.printState);
            ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        } else if (!systemState.udisk) {
            ShowMsgbox(textOopsUSBDriveNotDetected[GetLanguage()], NULL, 2000, lv_scr_act());
            return;
        } else {
            char text[20] = {0};
            snprintf(text, sizeof(text), "32\t%d\t%d", 1, videoId);
            SetPrinterItem(UI_SET_START_PRINT_FILE, strlen(text), text);
        }
    }
}

static void ui_event_buttonUpload(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    LV_UNUSED(code);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
}

static void ui_event_navigation(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    int userData;
    userData = (int)lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        switch (userData) {
        case 0:
            ChangePage(PAGE_PRINT_HOME);
            break;
        case 1:
            ChangePage(PAGE_AXIS_MOVE);
            break;
        case 2:
            ChangePage(PAGE_FILE_MANAGE);
            break;
        case 3:
            ChangePage(PAGE_SETTINGS);
            break;
        case 4:
            ChangePage(PAGE_CUSTOMER_SERVICE);
            break;
        default:
            break;
        }
    }
}

void ui_screen_VedioInfo_screen_init(void)
{
    ui_screen_VedioInfo = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_screen_VedioInfo, LV_OBJ_FLAG_SCROLLABLE);
    unsigned char language = GetLanguage();
    char text[40] = {0};
    panelNavigation = lv_obj_create(ui_screen_VedioInfo);
    lv_obj_set_width(panelNavigation, 80);
    lv_obj_set_height(panelNavigation, 480);
    lv_obj_clear_flag(panelNavigation, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelNavigation, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelNavigation, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelNavigation, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelNavigation, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageHome = lv_img_create(panelNavigation);
    lv_img_set_src(imageHome, &ui_img_shared_80x96_3);
    lv_obj_set_width(imageHome, 80);
    lv_obj_set_height(imageHome, 96);
    lv_obj_add_flag(imageHome, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageHome, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageHome, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(imageHome, LV_OBJ_FLAG_CLICKABLE);
    imageAxisMove = lv_img_create(panelNavigation);
    lv_img_set_src(imageAxisMove, &ui_img_shared_80x96_5);
    lv_obj_set_width(imageAxisMove, 80);
    lv_obj_set_height(imageAxisMove, 96);
    lv_obj_set_x(imageAxisMove, 0);
    lv_obj_set_y(imageAxisMove, 96);
    lv_obj_add_flag(imageAxisMove, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageAxisMove, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageAxisMove, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(imageAxisMove, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(imageAxisMove, LV_OBJ_FLAG_CLICKABLE);
    imageFiles = lv_img_create(panelNavigation);
    lv_img_set_src(imageFiles, &ui_img_shared_80x96_1);
    lv_obj_set_width(imageFiles, 80);
    lv_obj_set_height(imageFiles, 96);
    lv_obj_set_x(imageFiles, 0);
    lv_obj_set_y(imageFiles, 192);
    lv_obj_add_flag(imageFiles, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageFiles, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageFiles, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(imageFiles, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(imageFiles, LV_OBJ_FLAG_CLICKABLE);
    imageSettings = lv_img_create(panelNavigation);
    lv_img_set_src(imageSettings, &ui_img_shared_80x96_10);
    lv_obj_set_width(imageSettings, 80);
    lv_obj_set_height(imageSettings, 96);
    lv_obj_set_x(imageSettings, 0);
    lv_obj_set_y(imageSettings, 288);
    lv_obj_add_flag(imageSettings, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageSettings, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(imageSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(imageSettings, LV_OBJ_FLAG_CLICKABLE);
    imageService = lv_img_create(panelNavigation);
    lv_img_set_src(imageService, &ui_img_shared_80x96_7);
    lv_obj_set_width(imageService, 80);
    lv_obj_set_height(imageService, 96);
    lv_obj_set_x(imageService, 0);
    lv_obj_set_y(imageService, 384);
    lv_obj_add_flag(imageService, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageService, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageService, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(imageService, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(imageService, LV_OBJ_FLAG_CLICKABLE);
    panelBody = lv_obj_create(ui_screen_VedioInfo);
    lv_obj_set_width(panelBody, 720);
    lv_obj_set_height(panelBody, 480);
    lv_obj_set_x(panelBody, 80);
    lv_obj_set_y(panelBody, 0);
    lv_obj_clear_flag(panelBody, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelBody, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelBody, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelBody, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelBody, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelContent = lv_obj_create(panelBody);
    lv_obj_set_width(panelContent, 696);
    lv_obj_set_height(panelContent, 456);
    lv_obj_set_align(panelContent, LV_ALIGN_CENTER);
    lv_obj_clear_flag(panelContent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelContent, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelContent, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelTitle = lv_obj_create(panelContent);
    lv_obj_set_width(panelTitle, 665);
    lv_obj_set_height(panelTitle, 65);
    lv_obj_set_x(panelTitle, 10);
    lv_obj_set_y(panelTitle, 0);
    lv_obj_clear_flag(panelTitle, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelTitle, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelTitle, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelTitle, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelTitle, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelTitle, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelDetails = lv_label_create(panelTitle);
    lv_obj_set_width(labelDetails, LV_SIZE_CONTENT);
    lv_obj_set_height(labelDetails, 28);
    lv_obj_set_x(labelDetails, 15);
    lv_obj_set_y(labelDetails, 10);
    lv_obj_set_align(labelDetails, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelDetails, textDetails[language]);
    lv_obj_set_style_text_color(labelDetails, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelDetails, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelDetails, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelPicture = lv_obj_create(panelContent);
    lv_obj_set_width(panelPicture, 300);
    lv_obj_set_height(panelPicture, 300);
    lv_obj_set_x(panelPicture, 10);
    lv_obj_set_y(panelPicture, 80);
    lv_obj_clear_flag(panelPicture, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelPicture, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelPicture, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelPicture, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelPicture, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelPicture, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelPicture, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelPicture, 0, 0);
    imagePicture = lv_img_create(panelPicture);
    lv_obj_set_width(imagePicture, LV_SIZE_CONTENT);
    lv_obj_set_height(imagePicture, LV_SIZE_CONTENT);
    lv_obj_set_align(imagePicture, LV_ALIGN_CENTER);
    lv_obj_add_flag(imagePicture, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imagePicture, LV_OBJ_FLAG_SCROLLABLE);
    labelFileName = lv_label_create(panelContent);
    lv_obj_set_width(labelFileName, 358);
    lv_obj_set_height(labelFileName, LV_SIZE_CONTENT);
    lv_obj_set_x(labelFileName, 324);
    lv_obj_set_y(labelFileName, 86);
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "%s:  ", textFileName[language]);
    lv_label_set_text(labelFileName, text);
    lv_obj_set_style_text_color(labelFileName, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelFileName, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelFileName, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelFileName, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelNameValue = lv_label_create(panelContent);
    lv_obj_set_width(labelNameValue, 220);
    lv_obj_set_height(labelNameValue, 30);
    lv_obj_set_x(labelNameValue, 460);
    lv_obj_set_y(labelNameValue, 86);
    lv_label_set_long_mode(labelNameValue, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelNameValue, "file name:");
    lv_obj_set_style_text_color(labelNameValue, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNameValue, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNameValue, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelDate = lv_label_create(panelContent);
    lv_obj_set_width(labelDate, 358);
    lv_obj_set_height(labelDate, LV_SIZE_CONTENT);
    lv_obj_set_x(labelDate, 324);
    lv_obj_set_y(labelDate, 124);
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "%s:  ", textDate[language]);
    lv_label_set_text(labelDate, text);
    lv_obj_set_style_text_color(labelDate, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelDate, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelDate, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelDate, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelDateValue = lv_label_create(panelContent);
    lv_obj_set_width(labelDateValue, 220);
    lv_obj_set_height(labelDateValue, 30);
    lv_obj_set_x(labelDateValue, 460);
    lv_obj_set_y(labelDateValue, 124);
    lv_label_set_long_mode(labelDateValue, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelDateValue, "2022 10 22 13:45");
    lv_obj_set_style_text_color(labelDateValue, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelDateValue, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelDateValue, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelLength = lv_label_create(panelContent);
    lv_obj_set_width(labelLength, 358);
    lv_obj_set_height(labelLength, LV_SIZE_CONTENT);
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "%s:  ", textLength[language]);
    lv_label_set_text(labelLength, text);
    lv_obj_set_style_text_color(labelLength, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelLength, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelLength, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelLength, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelLengthValue = lv_label_create(panelContent);
    lv_obj_set_width(labelLengthValue, 220);
    lv_obj_set_height(labelLengthValue, 30);
    lv_obj_set_x(labelLengthValue, 460);
    lv_obj_set_y(labelLengthValue, 162);
    lv_label_set_long_mode(labelLengthValue, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelLengthValue, "file name:");
    lv_obj_set_style_text_color(labelLengthValue, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelLengthValue, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelLengthValue, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelCameraPosition = lv_label_create(panelContent);
    lv_obj_set_width(labelCameraPosition, LV_SIZE_CONTENT);
    lv_obj_set_height(labelCameraPosition, LV_SIZE_CONTENT);
    lv_label_set_text(labelCameraPosition, textCameraPosition[language]);
    lv_obj_set_style_text_color(labelCameraPosition, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelCameraPosition, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelCameraPosition, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelCameraPosition, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(labelCameraPosition, -2, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelColon = lv_label_create(panelContent);
    lv_obj_set_width(labelColon, LV_SIZE_CONTENT);
    lv_obj_set_height(labelColon, LV_SIZE_CONTENT);
    lv_label_set_text(labelColon, ":  ");
    lv_obj_set_style_text_color(labelColon, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelColon, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelColon, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelColon, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelCameraPositionValue = lv_label_create(panelContent);
    lv_obj_set_width(labelCameraPositionValue, LV_SIZE_CONTENT);
    lv_obj_set_height(labelCameraPositionValue, LV_SIZE_CONTENT);
    lv_label_set_text(labelCameraPositionValue, "");
    lv_obj_set_style_text_color(labelCameraPositionValue, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelCameraPositionValue, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelCameraPositionValue, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelCameraPositionValue, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(labelCameraPositionValue, -2, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelIntervalTitle = lv_label_create(panelContent);
    lv_obj_set_width(labelIntervalTitle, 130);
    lv_obj_set_height(labelIntervalTitle, 30);
    lv_obj_set_x(labelIntervalTitle, 324);
    lv_obj_set_y(labelIntervalTitle, 252);
    lv_label_set_long_mode(labelIntervalTitle, LV_LABEL_LONG_SCROLL_CIRCULAR);
    memset(text, 0, sizeof(text));
    lv_label_set_text(labelIntervalTitle, text);
    lv_obj_set_style_text_color(labelIntervalTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelIntervalTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelIntervalTitle, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelIntervalTitle, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelInterval = lv_label_create(panelContent);
    lv_obj_set_width(labelInterval, 220);
    lv_obj_set_height(labelInterval, 30);
    lv_obj_set_x(labelInterval, 460);
    lv_obj_set_y(labelInterval, 252);
    lv_label_set_long_mode(labelInterval, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelInterval, "file name:");
    lv_obj_set_style_text_color(labelInterval, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelInterval, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelInterval, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelFrameRateTitle = lv_label_create(panelContent);
    lv_obj_set_width(labelFrameRateTitle, 130);
    lv_obj_set_height(labelFrameRateTitle, 30);
    lv_obj_set_x(labelFrameRateTitle, 324);
    lv_obj_set_y(labelFrameRateTitle, 290);
    lv_label_set_long_mode(labelFrameRateTitle, LV_LABEL_LONG_SCROLL_CIRCULAR);
    memset(text, 0, sizeof(text));
    lv_label_set_text(labelFrameRateTitle, text);
    lv_obj_set_style_text_color(labelFrameRateTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelFrameRateTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelFrameRateTitle, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelFrameRateTitle, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelFrameRate = lv_label_create(panelContent);
    lv_obj_set_width(labelFrameRate, 220);
    lv_obj_set_height(labelFrameRate, 30);
    lv_obj_set_x(labelFrameRate, 460);
    lv_obj_set_y(labelFrameRate, 290);
    lv_label_set_long_mode(labelFrameRate, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelFrameRate, "file name:");
    lv_obj_set_style_text_color(labelFrameRate, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelFrameRate, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelFrameRate, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonExport = lv_btn_create(panelContent);
    lv_obj_set_width(buttonExport, 116);
    lv_obj_set_height(buttonExport, 60);
    lv_obj_set_x(buttonExport, 419);
    lv_obj_set_y(buttonExport, 381);
    lv_obj_add_flag(buttonExport, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonExport, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonExport, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonExport, lv_color_hex(0x28292D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonExport, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonExport, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(buttonExport, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonExport, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(buttonExport, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(buttonExport, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonExport, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonExport, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonExport, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(buttonExport, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonExport, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonExport, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonExport, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonExport, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_pad_all(buttonExport, 0, 0);
    labelExport = lv_label_create(buttonExport);
    lv_obj_set_width(labelExport, LV_SIZE_CONTENT);
    lv_obj_set_height(labelExport, LV_SIZE_CONTENT);
    lv_obj_set_align(labelExport, LV_ALIGN_CENTER);
    lv_label_set_text(labelExport, textExport[language]);
    lv_obj_set_style_text_align(labelExport, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelExport, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonUpload = lv_btn_create(panelContent);
    lv_obj_set_width(buttonUpload, 116);
    lv_obj_set_height(buttonUpload, 60);
    lv_obj_set_x(buttonUpload, 278);
    lv_obj_set_y(buttonUpload, 381);
    lv_obj_add_flag(buttonUpload, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonUpload, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonUpload, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonUpload, lv_color_hex(0x28292D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonUpload, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonUpload, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(buttonUpload, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonUpload, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(buttonUpload, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(buttonUpload, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonUpload, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonUpload, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonUpload, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(buttonUpload, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonUpload, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(buttonUpload, LV_OBJ_FLAG_HIDDEN);
    labelUpload = lv_label_create(buttonUpload);
    lv_obj_set_width(labelUpload, 110);
    lv_obj_set_height(labelUpload, LV_SIZE_CONTENT);
    lv_obj_set_align(labelUpload, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelUpload, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelUpload, textUpload[language]);
    lv_obj_set_style_text_align(labelUpload, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelUpload, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonBack = lv_btn_create(panelContent);
    lv_obj_set_width(buttonBack, 116);
    lv_obj_set_height(buttonBack, 60);
    lv_obj_set_x(buttonBack, 560);
    lv_obj_set_y(buttonBack, 381);
    lv_obj_add_flag(buttonBack, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonBack, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonBack, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonBack, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(buttonBack, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(buttonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonBack, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(buttonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonBack, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelBack = lv_label_create(buttonBack);
    lv_obj_set_width(labelBack, lv_pct(100));
    lv_obj_set_height(labelBack, LV_SIZE_CONTENT);
    lv_obj_set_align(labelBack, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelBack, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelBack, textBack[language]);
    lv_obj_set_style_text_align(labelBack, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBack, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(buttonBack, ui_event_buttonBack, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonExport, ui_event_buttonExport, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonUpload, ui_event_buttonUpload, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(imageHome, ui_event_navigation, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(imageAxisMove, ui_event_navigation, LV_EVENT_ALL, (void *)1);
    lv_obj_add_event_cb(imageFiles, ui_event_navigation, LV_EVENT_ALL, (void *)2);
    lv_obj_add_event_cb(imageSettings, ui_event_navigation, LV_EVENT_ALL, (void *)3);
    lv_obj_add_event_cb(imageService, ui_event_navigation, LV_EVENT_ALL, (void *)4);
    lv_obj_add_flag(labelIntervalTitle, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(labelFrameRateTitle, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(labelInterval, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(labelFrameRate, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(labelNameValue, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(labelDateValue, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(labelLengthValue, LV_OBJ_FLAG_HIDDEN);
    VideoInfoAlign();
}

static void VideoInfoAlign(void)
{
    if (labelFileName != NULL && labelDate != NULL) {
        lv_obj_align_to(labelDate, labelFileName, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 10);
    }
    if (labelLength != NULL && labelDate != NULL) {
        lv_obj_align_to(labelLength, labelDate, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 10);
    }
    if (labelCameraPosition != NULL && labelLength != NULL) {
        lv_obj_align_to(labelCameraPosition, labelLength, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 10);
    }
    if (labelColon != NULL && labelCameraPosition != NULL) {
        lv_obj_align_to(labelColon, labelCameraPosition, LV_ALIGN_OUT_RIGHT_MID, 0, 0);
    }
    if (labelCameraPositionValue != NULL && labelColon != NULL) {
        lv_obj_align_to(labelCameraPositionValue, labelCameraPosition, LV_ALIGN_OUT_RIGHT_TOP, 18, 0);
    }
    if (buttonExport != NULL && buttonBack != NULL) {
        lv_obj_align_to(buttonExport, buttonBack, LV_ALIGN_OUT_LEFT_MID, -20, 0);
    }
    if (buttonExport != NULL && buttonUpload != NULL) {
        lv_obj_align_to(buttonUpload, buttonExport, LV_ALIGN_OUT_LEFT_MID, -20, 0);
    }
}

void VideoInfoShow(short id, const char *name, const char *picture, long long time, unsigned int duration,
                   unsigned char location, unsigned short interval, unsigned char frameRate)
{
    if (id <= 0 || name == NULL || *name == '\0') {
        videoId = 0;
        lv_label_set_text(labelNameValue, "");
        lv_label_set_text(labelDateValue, "");
        lv_label_set_text(labelLengthValue, "");
        lv_label_set_text(labelCameraPositionValue, "");
        lv_label_set_text(labelInterval, "");
        lv_label_set_text(labelFrameRate, "");
        VideoInfoAlign();
        return;
    }
    videoId = id;
    if (picture != NULL) {
        char source[256] = {0};
        snprintf(source, sizeof(source), "%s:%s", "S", picture);
        logcImpl(1, "k1_horizontal_ui/ui_screen_VedioInfo.c:654", "png_src:%s", source);
        lv_img_set_src(imagePicture, source);
        lv_obj_update_layout(imagePicture);
        lv_coord_t width = lv_obj_get_width(imagePicture);
        lv_coord_t height = lv_obj_get_height(imagePicture);
        if (width > 0 && height > 0) {
            lv_coord_t size = LV_MAX(width, height);
            int scale = 300 * 256 / size;
            logcImpl(1, "k1_horizontal_ui/ui_screen_VedioInfo.c:664",
                     "delay vedio infoimg width: %d,height:%d, scale:%d", width, height, scale);
            lv_img_set_zoom(imagePicture, scale);
        } else {
            logcImpl(2, "k1_horizontal_ui/ui_screen_VedioInfo.c:669", "Udelay vedio infoimg width: %d,height:%d", width,
                     height);
        }
    }
    int length = strlen(name) + 3;
    if (length <= 19) {
        length = 20;
    }
    char text[256] = {0};
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "  %s", name);
    LabelSetValue(labelFileName, text);
    memset(text, 0, sizeof(text));
    time_t seconds = time;
    struct tm *date = localtime(&seconds);
    snprintf(text, sizeof(text), "  %d/%02d/%02d %02d:%02d", date->tm_year + 1900, date->tm_mon + 1, date->tm_mday,
             date->tm_hour, date->tm_min);
    LabelSetValue(labelDate, text);
    memset(text, 0, sizeof(text));
    if (duration <= 59) {
        snprintf(text, sizeof(text), "  %ds", duration);
    } else {
        snprintf(text, sizeof(text), "  %dm%02ds", duration / 60, duration % 60);
    }
    LabelSetValue(labelLength, text);
    memset(text, 0, sizeof(text));
    sprintf(text, "%s",
            location != 0 ? textWhenExtruderMovesAway[GetLanguage()] : textStartPositionOfEachLayer[GetLanguage()]);
    lv_label_set_text(labelCameraPositionValue, text);
    memset(text, 0, sizeof(text));
    sprintf(text, "%d", interval);
    lv_label_set_text(labelInterval, text);
    memset(text, 0, sizeof(text));
    sprintf(text, "%d", frameRate);
    lv_label_set_text(labelFrameRate, text);
    VideoInfoAlign();
    return;
}

void VideoInfoShowLanguage(void)
{
    unsigned char language = GetLanguage();
    char text[256] = {0};
    if (labelDetails != NULL) {
        lv_label_set_text(labelDetails, textDetails[language]);
    }
    if (labelFileName != NULL) {
        LabelSetName(labelFileName, textFileName[language]);
    }
    if (labelDate != NULL) {
        LabelSetName(labelDate, textDate[language]);
    }
    if (labelLength != NULL) {
        LabelSetName(labelLength, textLength[language]);
    }
    if (labelCameraPosition != NULL) {
        lv_obj_set_width(labelCameraPosition, LV_SIZE_CONTENT);
        lv_obj_update_layout(labelCameraPosition);
        lv_label_set_text(labelCameraPosition, textCameraPosition[language]);
        lv_obj_update_layout(labelCameraPosition);
        lv_coord_t width = lv_obj_get_width(labelCameraPosition);
        if (width > 120) {
            lv_obj_set_width(labelCameraPosition, 120);
            width = 120;
        }
        lv_coord_t colonWidth = lv_obj_get_width(labelColon);
        lv_obj_set_width(labelCameraPositionValue, 356 - width + 2 - colonWidth);
    }
    if (labelIntervalTitle != NULL) {
        memset(text, 0, sizeof(text));
        lv_label_set_text(labelIntervalTitle, text);
    }
    if (labelFrameRateTitle != NULL) {
        memset(text, 0, sizeof(text));
        lv_label_set_text(labelFrameRateTitle, text);
    }
    if (labelExport != NULL) {
        lv_label_set_text(labelExport, textExport[language]);
        lv_obj_update_layout(labelExport);
        lv_coord_t width = lv_obj_get_width(labelExport);
        if (width > 104) {
            lv_obj_set_width(buttonExport, width + 12);
        } else {
            lv_obj_set_width(buttonExport, 116);
        }
    }
    if (labelBack != NULL) {
        lv_label_set_text(labelBack, textBack[language]);
    }
    if (labelUpload != NULL) {
        lv_label_set_text(labelUpload, textUpload[language]);
    }
    VideoInfoAlign();
}

static void VideoInfoExportTimeout(lv_timer_t *timer)
{
    LV_UNUSED(timer);
    if (timerExport != NULL) {
        timerExport = NULL;
        logcImpl(1, "k1_horizontal_ui/ui_screen_VedioInfo.c:811", "export_proccess_show_timeout set NULL");
        CancelMsgbox();
    }
    logcImpl(1, "k1_horizontal_ui/ui_screen_VedioInfo.c:815", "export_video_proccess_show_timeout_handle");
}

void VideoInfoShowExport(int percent)
{
    char text[256] = {0};
    if (percent > 100) {
        if (timerExport != NULL) {
            timerExport = NULL;
        }
        snprintf(text, sizeof(text), "%s", textExportSuccessful[GetLanguage()]);
        ShowMsgbox(text, NULL, 1000, lv_layer_top());
    } else if (percent < 0) {
        if (timerExport != NULL) {
            timerExport = NULL;
        }
        snprintf(text, sizeof(text), "%s", textExportFailed_2[GetLanguage()]);
        ShowMsgbox(text, NULL, 1000, lv_layer_top());
    } else {
        snprintf(text, sizeof(text), "%s:%d%%", textExportingFiles[GetLanguage()], percent);
        ShowMsgbox(text, NULL, 0, lv_layer_top());
        if (timerExport == NULL) {
            timerExport = lv_timer_create(VideoInfoExportTimeout, 5000, NULL);
        }
        lv_timer_reset(timerExport);
        lv_timer_set_repeat_count(timerExport, 1);
        logcImpl(1, "k1_horizontal_ui/ui_screen_VedioInfo.c:851", "-------exprot video proccess : %d", percent);
    }
}
