/* The list of time-lapse videos.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_screen_CameraList.c (0x14c84c-0x14e704), 1:1 reference. GPLv3. */
#include "ui_screen_CameraList.h"

#include "language.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "lvgl_horizontal_screen_interface.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_custom_vedioinfo_part.h"
#include "ui_screen_VedioInfo.h"
#include "ui_Screen_Widgets.h"

lv_obj_t *ui_screen_CameraList;
static lv_obj_t *panelNavigation;
static lv_obj_t *imageHome;
static lv_obj_t *imageAxisMove;
static lv_obj_t *imageFiles;
static lv_obj_t *imageSettings;
static lv_obj_t *imageService;
static lv_obj_t *panelBody;
static lv_obj_t *panelContent;
static lv_obj_t *panelTitle;
static lv_obj_t *labelVideoList;
static lv_obj_t *labelNothingHere;
static lv_obj_t *buttonBack;
static lv_obj_t *labelBack;
static unsigned short videoCount;
static unsigned short curIndex;
static int currentPage;
static VideoPart *videoParts[3];

static void CameraListNextPage(void);
static void CameraListPreviousPage(void);

static void ui_event_buttonBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        ChangePage(PAGE_CAMERA_SETTINGS);
    }
}

static void ui_event_screen_CameraList(lv_event_t *e)
{
    (void)e;
    lv_indev_wait_release(lv_indev_get_act());
    lv_dir_t gestureDir = lv_indev_get_gesture_dir(lv_indev_get_act());
    if (gestureDir == LV_DIR_BOTTOM) {
        CameraListPreviousPage();
    } else if (gestureDir == LV_DIR_TOP) {
        CameraListNextPage();
    }
}

static void ui_event_navigation(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_CLICKED) {
        if (target == imageHome) {
            ChangePage(PAGE_PRINT_HOME);
        }
        if (target == imageAxisMove) {
            ChangePage(PAGE_AXIS_MOVE);
        }
        if (target == imageFiles) {
            ChangePage(PAGE_FILE_MANAGE);
        }
        if (target == imageSettings) {
            ChangePage(PAGE_SETTINGS);
        }
        if (target == imageService) {
            ChangePage(PAGE_CUSTOMER_SERVICE);
        }
    }
}

void ui_screen_CameraList_screen_init(void)
{
    ui_screen_CameraList = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_screen_CameraList, LV_OBJ_FLAG_SCROLLABLE);
    unsigned char language = GetLanguage();
    panelNavigation = lv_obj_create(ui_screen_CameraList);
    lv_obj_set_width(panelNavigation, 80);
    lv_obj_set_height(panelNavigation, 480);
    lv_obj_clear_flag(panelNavigation, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(panelNavigation, LV_OBJ_FLAG_GESTURE_BUBBLE);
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
    lv_obj_clear_flag(imageHome, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_set_style_radius(imageHome, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageAxisMove = lv_img_create(panelNavigation);
    lv_img_set_src(imageAxisMove, &ui_img_shared_80x96_5);
    lv_obj_set_width(imageAxisMove, 80);
    lv_obj_set_height(imageAxisMove, 96);
    lv_obj_set_x(imageAxisMove, 0);
    lv_obj_set_y(imageAxisMove, 96);
    lv_obj_add_flag(imageAxisMove, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageAxisMove, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(imageAxisMove, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_set_style_radius(imageAxisMove, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(imageAxisMove, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageFiles = lv_img_create(panelNavigation);
    lv_img_set_src(imageFiles, &ui_img_shared_80x96_1);
    lv_obj_set_width(imageFiles, 80);
    lv_obj_set_height(imageFiles, 96);
    lv_obj_set_x(imageFiles, 0);
    lv_obj_set_y(imageFiles, 192);
    lv_obj_add_flag(imageFiles, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageFiles, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(imageFiles, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_set_style_radius(imageFiles, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(imageFiles, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageSettings = lv_img_create(panelNavigation);
    lv_img_set_src(imageSettings, &ui_img_shared_80x96_10);
    lv_obj_set_width(imageSettings, 80);
    lv_obj_set_height(imageSettings, 96);
    lv_obj_set_x(imageSettings, 0);
    lv_obj_set_y(imageSettings, 288);
    lv_obj_add_flag(imageSettings, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageSettings, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(imageSettings, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_set_style_radius(imageSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(imageSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageService = lv_img_create(panelNavigation);
    lv_img_set_src(imageService, &ui_img_shared_80x96_7);
    lv_obj_set_width(imageService, 80);
    lv_obj_set_height(imageService, 96);
    lv_obj_set_x(imageService, 0);
    lv_obj_set_y(imageService, 384);
    lv_obj_add_flag(imageService, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageService, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(imageService, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_set_style_radius(imageService, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(imageService, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelBody = lv_obj_create(ui_screen_CameraList);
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
    lv_obj_clear_flag(panelTitle, LV_OBJ_FLAG_GESTURE_BUBBLE);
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
    labelVideoList = lv_label_create(panelTitle);
    lv_obj_set_width(labelVideoList, LV_SIZE_CONTENT);
    lv_obj_set_height(labelVideoList, LV_SIZE_CONTENT);
    lv_obj_set_x(labelVideoList, 15);
    lv_obj_set_y(labelVideoList, 0);
    lv_obj_set_align(labelVideoList, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelVideoList, textVideoList[language]);
    lv_obj_clear_flag(labelVideoList, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_set_style_text_color(labelVideoList, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelVideoList, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelVideoList, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    signed char count = 0;
    videoParts[count++] = VideoPartCreate(panelContent, 0, 90);
    videoParts[count++] = VideoPartCreate(panelContent, 0, 208);
    videoParts[count++] = VideoPartCreate(panelContent, 0, 326);
    labelNothingHere = lv_label_create(panelContent);
    lv_obj_set_width(labelNothingHere, LV_SIZE_CONTENT);
    lv_obj_set_height(labelNothingHere, LV_SIZE_CONTENT);
    lv_obj_set_align(labelNothingHere, LV_ALIGN_CENTER);
    lv_obj_set_y(labelNothingHere, 34);
    lv_label_set_text(labelNothingHere, textNothingHere_1[language]);
    lv_obj_add_flag(labelNothingHere, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_text_color(labelNothingHere, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNothingHere, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelNothingHere, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNothingHere, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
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
    lv_obj_add_event_cb(ui_screen_CameraList, ui_event_screen_CameraList, LV_EVENT_GESTURE, NULL);
    lv_obj_add_flag(imageHome, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(imageAxisMove, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(imageFiles, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(imageSettings, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(imageService, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(imageHome, ui_event_navigation, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(imageAxisMove, ui_event_navigation, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(imageFiles, ui_event_navigation, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(imageSettings, ui_event_navigation, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(imageService, ui_event_navigation, LV_EVENT_ALL, NULL);
}

static void CameraListNextPage(void)
{
    unsigned char language = GetLanguage();
    if (videoCount == 0) {
        ShowMsgbox(textNothingHere_3[language], NULL, 1000, lv_scr_act());
        return;
    }
    if (curIndex >= videoCount) {
        ShowMsgbox(textAlreadyOnTheLastPage[language], NULL, 1000, lv_scr_act());
        return;
    }
    currentPage++;
    if (curIndex + 3 < videoCount) {
        CmdGetVideos(curIndex + 1, 3);
        curIndex += 3;
    } else {
        CmdGetVideos(curIndex + 1, videoCount - curIndex);
        curIndex += videoCount - curIndex + 1;
    }
    logcImpl(1, "k1_horizontal_ui/ui_screen_CameraList.c:344", "next    cur_index = %d", curIndex);
}

static void CameraListPreviousPage(void)
{
    unsigned char language = GetLanguage();
    if (videoCount == 0) {
        ShowMsgbox(textNothingHere_3[language], NULL, 1000, lv_scr_act());
        return;
    }
    if (currentPage == 0) {
        ShowMsgbox(textAlreadyOnTheFirstPage[language], NULL, 1000, lv_scr_act());
        return;
    }
    currentPage--;
    curIndex = (currentPage + 1) * 3;
    CmdGetVideos(currentPage * 3 + 1, 3);
    logcImpl(1, "k1_horizontal_ui/ui_screen_CameraList.c:365", "prev    cur_index = %d, currentPage:%d", curIndex,
             currentPage);
}

void CameraListShowCount(unsigned short count)
{
    videoCount = count;
    if (count == 0) {
        videoCount = 0;
        curIndex = 0;
        CameraListShowVideos(NULL, 1);
        if (labelNothingHere != NULL) {
            lv_obj_clear_flag(labelNothingHere, LV_OBJ_FLAG_HIDDEN);
        }
        return;
    } else {
        curIndex = 0;
        currentPage = 0;
        if (labelNothingHere != NULL) {
            lv_obj_add_flag(labelNothingHere, LV_OBJ_FLAG_HIDDEN);
        }
        if (curIndex + 2 < videoCount) {
            CmdGetVideos(curIndex + 1, 3);
            curIndex += 3;
        } else {
            CmdGetVideos(curIndex, videoCount - curIndex);
            curIndex = videoCount;
        }
    }
}

void CameraListShowVideos(VideoInfo *videos, int count)
{
    if (videos == NULL || count < 0) {
        count = 0;
    }
    for (int i = 0; i < 3; i++) {
        if (videoParts[i] != NULL && videoParts[i]->panel != NULL) {
            if (i < count) {
                lv_obj_clear_flag(videoParts[i]->panel, LV_OBJ_FLAG_HIDDEN);
                VideoPartSetVideo(videoParts[i], &videos[i], currentPage * 3 + i + 1);
            } else {
                lv_obj_add_flag(videoParts[i]->panel, LV_OBJ_FLAG_HIDDEN);
            }
        } else {
            continue;
        }
    }
}

void CameraListShowLanguage(void)
{
    unsigned char language = GetLanguage();
    if (labelBack != NULL) {
        lv_label_set_text(labelBack, textBack[language]);
        FitLabel(labelBack, lv_font24.font, 0, 0, 300, 0);
        lv_obj_update_layout(buttonBack);
        FitButton(buttonBack, labelBack, 10, 0, 116, 60);
    }
    if (labelVideoList != NULL) {
        lv_label_set_text(labelVideoList, textVideoList[language]);
    }
    for (signed char i = 0; i < 3; i++) {
        VideoPartShowLanguage(videoParts[i]);
    }
    if (labelNothingHere != NULL) {
        lv_label_set_text(labelNothingHere, textNothingHere_1[language]);
    }
    VideoInfoShowLanguage();
}
