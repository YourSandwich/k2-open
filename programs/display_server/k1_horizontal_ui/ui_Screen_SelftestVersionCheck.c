/* Look for an update, in the first start. The button UPDATES THE PRINTER over the network when there is a newer version.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_SelftestVersionCheck.c (0xe3da8-0xe7440), 1:1 reference. GPLv3. */
#include "ui_Screen_SelftestVersionCheck.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "custom.h"
#include "FileManager.h"
#include "language.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "mystyle.h"
#include "ServerMessage.h"
#include "ShareState.h"
#include "stock_data.h"
#include "SystemCmd.h"
#include "ui.h"
#include "ui_Screen_Settings.h"
#include "ui_Screen_Updateversion.h"
#include "ui_Screen_Widgets.h"

lv_obj_t *ui_Screen_SelftestVersionCheck;
static int shownState = 5; /* 0 looks, 1 failed, 2 nothing new, 3 a new version, 4 installs it, 5 before the first */
static lv_obj_t *panelContent;
static lv_obj_t *labelTitle;
static lv_obj_t *buttonNext;
static lv_obj_t *labelNext;
static lv_obj_t *buttonPrev;
static lv_obj_t *labelPrev;
static lv_obj_t *buttonSkip;
static lv_obj_t *labelSkip;
static lv_obj_t *panelChecking;
static lv_obj_t *gifChecking;
static lv_obj_t *labelChecking;
static lv_obj_t *panelResult;
static lv_obj_t *imageResult;
static lv_obj_t *labelResult;
static lv_obj_t *labelReason;
static lv_obj_t *panelNew;
static lv_obj_t *labelVersion;
static lv_obj_t *labelNewVersion;
static lv_obj_t *labelSize;
static lv_obj_t *panelNews;
static lv_obj_t *labelNews;
static lv_obj_t *labelProgress;
static lv_obj_t *barProgress;
static bool checking;
static bool upgrading;

static void ui_event_buttonSkip(lv_event_t *e);
static void ui_event_buttonPrev(lv_event_t *e);
static void ui_event_buttonNext(lv_event_t *e);
static void ui_event_Screen_SelftestVersionCheck(lv_event_t *e);
static void ShowLanguage(void);
static void ShowState(int state);
static void ShowButtons(char prev, char next, char skip);
static void ShowNextText(const char *text);
static void PlayChecking(char play);
static void SetTitleFont(char isNew);

void ui_Screen_SelftestVersionCheck_screen_init(void)
{
    ui_Screen_SelftestVersionCheck = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_Screen_SelftestVersionCheck, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(ui_Screen_SelftestVersionCheck, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(ui_Screen_SelftestVersionCheck, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_Screen_SelftestVersionCheck, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelContent = lv_obj_create(ui_Screen_SelftestVersionCheck);
    lv_obj_set_width(panelContent, 800);
    lv_obj_set_height(panelContent, 480);
    lv_obj_set_align(panelContent, LV_ALIGN_TOP_MID);
    lv_obj_clear_flag(panelContent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelContent, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    unsigned char language = GetLanguage();
    labelTitle = lv_label_create(panelContent);
    lv_obj_set_width(labelTitle, 600);
    lv_obj_set_height(labelTitle, 32);
    lv_obj_set_y(labelTitle, 22);
    lv_obj_set_align(labelTitle, LV_ALIGN_TOP_MID);
    lv_label_set_text(labelTitle, "");
    lv_obj_set_style_text_color(labelTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelTitle, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelTitle, lv_font30.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonNext = lv_btn_create(panelContent);
    lv_obj_set_width(buttonNext, 146);
    lv_obj_set_height(buttonNext, 60);
    lv_obj_set_x(buttonNext, -200);
    lv_obj_set_y(buttonNext, 400);
    lv_obj_set_align(buttonNext, LV_ALIGN_TOP_RIGHT);
    lv_obj_add_flag(buttonNext, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonNext, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonNext, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonNext, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonNext, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonNext, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonNext, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelNext = lv_label_create(buttonNext);
    lv_obj_set_width(labelNext, LV_SIZE_CONTENT);
    lv_obj_set_height(labelNext, LV_SIZE_CONTENT);
    lv_obj_set_align(labelNext, LV_ALIGN_CENTER);
    lv_label_set_text(labelNext, "");
    lv_obj_set_style_text_color(labelNext, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNext, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNext, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(labelNext, -2, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonPrev = lv_btn_create(panelContent);
    lv_obj_set_width(buttonPrev, 146);
    lv_obj_set_height(buttonPrev, 60);
    lv_obj_set_x(buttonPrev, 200);
    lv_obj_set_y(buttonPrev, 400);
    lv_obj_set_align(buttonPrev, LV_ALIGN_TOP_LEFT);
    lv_obj_add_flag(buttonPrev, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonPrev, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonPrev, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonPrev, lv_color_hex(0x50535A), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonPrev, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonPrev, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonPrev, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelPrev = lv_label_create(buttonPrev);
    lv_obj_set_width(labelPrev, LV_SIZE_CONTENT);
    lv_obj_set_height(labelPrev, LV_SIZE_CONTENT);
    lv_obj_set_align(labelPrev, LV_ALIGN_CENTER);
    lv_label_set_text(labelPrev, textPrev[language]);
    lv_obj_set_style_text_color(labelPrev, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelPrev, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelPrev, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonSkip = lv_btn_create(panelContent);
    lv_obj_set_width(buttonSkip, 120);
    lv_obj_set_height(buttonSkip, 58);
    lv_obj_set_x(buttonSkip, -14);
    lv_obj_set_y(buttonSkip, 10);
    lv_obj_set_align(buttonSkip, LV_ALIGN_TOP_RIGHT);
    lv_obj_add_flag(buttonSkip, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonSkip, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonSkip, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonSkip, lv_color_hex(0x28292D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonSkip, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonSkip, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonSkip, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(buttonSkip, LV_OBJ_FLAG_HIDDEN);
    labelSkip = lv_label_create(buttonSkip);
    lv_obj_set_width(labelSkip, lv_pct(96));
    lv_obj_set_height(labelSkip, LV_SIZE_CONTENT);
    lv_obj_set_align(labelSkip, LV_ALIGN_CENTER);
    lv_label_set_text(labelSkip, textSkip[language]);
    lv_obj_set_style_text_color(labelSkip, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelSkip, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelSkip, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelSkip, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelChecking = lv_obj_create(panelContent);
    lv_obj_set_width(panelChecking, 708);
    lv_obj_set_height(panelChecking, 290);
    lv_obj_set_y(panelChecking, 82);
    lv_obj_set_align(panelChecking, LV_ALIGN_TOP_MID);
    lv_obj_clear_flag(panelChecking, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelChecking, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelChecking, lv_color_hex(0x1C1C1D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelChecking, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(panelChecking, lv_color_hex(0x080809), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_main_stop(panelChecking, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_stop(panelChecking, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_dir(panelChecking, LV_GRAD_DIR_VER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelChecking, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelChecking, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelChecking, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelChecking, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelChecking, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    gifChecking = lv_gif_create(panelChecking);
    lv_gif_set_src(gifChecking, &ui_img_shared_40x40);
    lv_obj_set_width(gifChecking, LV_SIZE_CONTENT);
    lv_obj_set_height(gifChecking, LV_SIZE_CONTENT);
    lv_obj_set_y(gifChecking, 104);
    lv_obj_set_align(gifChecking, LV_ALIGN_TOP_MID);
    lv_obj_add_flag(gifChecking, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(gifChecking, LV_OBJ_FLAG_SCROLLABLE);
    PlayChecking(0);
    labelChecking = lv_label_create(panelChecking);
    lv_label_set_long_mode(labelChecking, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(labelChecking, lv_pct(96));
    lv_obj_set_height(labelChecking, LV_SIZE_CONTENT);
    lv_obj_set_y(labelChecking, 162);
    lv_obj_set_align(labelChecking, LV_ALIGN_TOP_MID);
    lv_label_set_text(labelChecking, textCheckingForUpdates[language]);
    lv_obj_set_style_text_color(labelChecking, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelChecking, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelChecking, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelChecking, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelResult = lv_obj_create(panelContent);
    lv_obj_set_width(panelResult, 708);
    lv_obj_set_height(panelResult, 290);
    lv_obj_set_y(panelResult, 82);
    lv_obj_set_align(panelResult, LV_ALIGN_TOP_MID);
    lv_obj_clear_flag(panelResult, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelResult, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelResult, lv_color_hex(0x1C1C1E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelResult, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(panelResult, lv_color_hex(0x080808), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_main_stop(panelResult, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_stop(panelResult, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_dir(panelResult, LV_GRAD_DIR_VER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelResult, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelResult, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelResult, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelResult, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelResult, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    char path[256] = {0};
    imageResult = lv_img_create(panelResult);
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_ver_check_failed.png");
    lv_img_set_src(imageResult, path);
    lv_obj_set_width(imageResult, LV_SIZE_CONTENT);
    lv_obj_set_height(imageResult, LV_SIZE_CONTENT);
    lv_obj_set_y(imageResult, 89);
    lv_obj_set_align(imageResult, LV_ALIGN_TOP_MID);
    lv_obj_add_flag(imageResult, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageResult, LV_OBJ_FLAG_SCROLLABLE);
    labelResult = lv_label_create(panelResult);
    lv_obj_set_width(labelResult, lv_pct(98));
    lv_obj_set_height(labelResult, LV_SIZE_CONTENT);
    lv_obj_set_y(labelResult, 162);
    lv_obj_set_align(labelResult, LV_ALIGN_TOP_MID);
    lv_label_set_text(labelResult, "");
    lv_obj_set_style_text_letter_space(labelResult, -1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelResult, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelResult, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelResult, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelResult, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelReason = lv_label_create(panelResult);
    lv_obj_set_width(labelReason, lv_pct(98));
    lv_obj_set_height(labelReason, LV_SIZE_CONTENT);
    lv_label_set_long_mode(labelReason, LV_LABEL_LONG_WRAP);
    lv_obj_set_y(labelReason, 200);
    lv_obj_set_align(labelReason, LV_ALIGN_TOP_MID);
    lv_label_set_text(labelReason, "");
    lv_obj_set_style_text_color(labelReason, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelReason, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelReason, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelReason, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelNew = lv_obj_create(panelContent);
    lv_obj_set_width(panelNew, 708);
    lv_obj_set_height(panelNew, 290);
    lv_obj_set_y(panelNew, 82);
    lv_obj_set_align(panelNew, LV_ALIGN_TOP_MID);
    lv_obj_add_flag(panelNew, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(panelNew, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelNew, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelNew, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelNew, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelNew, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelNew, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelVersion = lv_label_create(panelNew);
    lv_obj_set_width(labelVersion, 500);
    lv_obj_set_height(labelVersion, LV_SIZE_CONTENT);
    lv_obj_align(labelVersion, LV_ALIGN_TOP_LEFT, 32, 20);
    lv_label_set_text_fmt(labelVersion, "%s:", textYourVersion[language]);
    lv_obj_set_style_text_color(labelVersion, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelVersion, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelVersion, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelNewVersion = lv_label_create(panelNew);
    lv_obj_set_width(labelNewVersion, 500);
    lv_obj_set_height(labelNewVersion, LV_SIZE_CONTENT);
    lv_obj_align(labelNewVersion, LV_ALIGN_TOP_LEFT, 32, 59);
    lv_label_set_text_fmt(labelNewVersion, "%s:", textLatestVersion[language]);
    lv_obj_set_style_text_color(labelNewVersion, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelNewVersion, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNewVersion, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelSize = lv_label_create(panelNew);
    lv_obj_set_width(labelSize, 200);
    lv_obj_set_height(labelSize, 24);
    lv_obj_set_x(labelSize, -30);
    lv_obj_set_y(labelSize, 59);
    lv_obj_set_align(labelSize, LV_ALIGN_TOP_RIGHT);
    lv_label_set_text(labelSize, "15MB");
    lv_obj_set_style_text_color(labelSize, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelSize, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelSize, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelSize, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelNews = lv_obj_create(panelNew);
    lv_obj_set_width(panelNews, 650);
    lv_obj_set_height(panelNews, 165);
    lv_obj_align(panelNews, LV_ALIGN_TOP_LEFT, 30, 106);
    lv_obj_add_flag(panelNews, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelNews, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelNews, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelNews, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelNews, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelNews, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelNews = lv_label_create(panelNews);
    lv_obj_set_width(labelNews, 640);
    lv_obj_set_height(labelNews, LV_SIZE_CONTENT);
    lv_label_set_long_mode(labelNews, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelNews, "");
    lv_obj_set_style_text_color(labelNews, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNews, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelNews, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNews, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(labelNews, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelProgress = lv_label_create(panelNew);
    lv_obj_set_width(labelProgress, lv_pct(96));
    lv_obj_set_height(labelProgress, LV_SIZE_CONTENT);
    lv_obj_set_y(labelProgress, 228);
    lv_obj_set_align(labelProgress, LV_ALIGN_TOP_MID);
    lv_label_set_text(labelProgress, "");
    lv_obj_set_style_text_color(labelProgress, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelProgress, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelProgress, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelProgress, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    barProgress = lv_bar_create(panelNew);
    lv_bar_set_value(barProgress, 0, LV_ANIM_OFF);
    lv_obj_set_width(barProgress, 420);
    lv_obj_set_height(barProgress, 8);
    lv_obj_set_y(barProgress, 265);
    lv_obj_set_align(barProgress, LV_ALIGN_TOP_MID);
    lv_obj_set_style_radius(barProgress, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(barProgress, lv_color_hex(0x50535A), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(barProgress, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(barProgress, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(barProgress, 0, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(barProgress, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(barProgress, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(buttonNext, ui_event_buttonNext, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonPrev, ui_event_buttonPrev, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonSkip, ui_event_buttonSkip, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_Screen_SelftestVersionCheck, ui_event_Screen_SelftestVersionCheck, LV_EVENT_ALL, NULL);
}

static void ui_event_buttonSkip(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        ChangePage(PAGE_SELFTEST_TIPS);
    }
}

static void ui_event_buttonPrev(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        ChangePage(PAGE_SELFTEST_DEVICE_BINDING);
    }
}

static void ui_event_buttonNext(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        if (shownState == 1) {
            ShowState(0);
        } else if (shownState == 3 || shownState == 4) {
            char *version = lv_label_get_text(labelVersion);
            char *newVersion = lv_label_get_text(labelNewVersion);
            if (version == NULL) {
                return;
            }
            char *current = strchr(version, ':');
            char *offered = strchr(newVersion, ':');
            if (current == NULL || strlen(current) <= 1) {
                return;
            }
            if (offered == NULL || strlen(offered) <= 1) {
                return;
            }
            uint64_t currentNumber = SystemCmdVersionToNumber(&current[1]);
            uint64_t offeredNumber = SystemCmdVersionToNumber(&offered[1]);
            uint64_t languageNumber = SystemCmdVersionToNumber("1.3.2.20");
            if (currentNumber > offeredNumber && offeredNumber <= languageNumber && GetLanguage() == 10) {
                CmdSetLanguage(1);
            }
            upgrading = 1;
            CmdUpgradeOnline();
            if (shownState == 3) {
                ShowState(4);
            } else {
                ShowButtons(0, 0, 0);
            }
        } else {
            ChangePage(PAGE_SELFTEST_TIPS);
        }
    }
}

static void ui_event_Screen_SelftestVersionCheck(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_SCREEN_LOADED) {
        ShowLanguage();
        if (shownState != 3 && shownState != 4 && !checking) {
            if (!HasNetwork() || systemState.mqttState == 0) {
                ShowState(1);
            } else {
                ShowState(0);
            }
        }
    }
}

bool SelftestVersionCheckIsRunning(void)
{
    if (ui_Screen_SelftestVersionCheck == NULL) {
        return 0;
    }
    if (checking) {
        return 1;
    }
    if (upgrading) {
        return 1;
    }
    return 0;
}

static void ShowLanguage(void)
{
    if (ui_Screen_SelftestVersionCheck == NULL) {
        return;
    }
    unsigned char language = GetLanguage();
    if (labelTitle != NULL) {
        if (shownState == 3 || shownState == 4) {
            lv_label_set_text(labelTitle, textNewPrinterVersionAvailable[language]);
            SetTitleFont(1);
        } else {
            lv_label_set_text(labelTitle, textVersionChecking[language]);
            SetTitleFont(0);
        }
    }
    if (labelNext != NULL) {
        if (shownState == 3 || shownState == 4) {
            ShowNextText(textUpgrade[language]);
        } else if (shownState == 1) {
            ShowNextText(textTryAgain[language]);
        } else {
            ShowNextText(textNext[language]);
        }
    }
    if (labelVersion != NULL) {
        LabelSetName(labelVersion, textYourVersion[language]);
    }
    if (labelNewVersion != NULL) {
        LabelSetName(labelNewVersion, textLatestVersion[language]);
    }
    if (labelPrev != NULL) {
        lv_label_set_text(labelPrev, textPrev[language]);
    }
    if (labelSkip != NULL) {
        lv_label_set_text(labelSkip, textSkip[language]);
        if (language == 2 || language == 7) {
            lv_obj_set_style_text_font(labelSkip, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        } else {
            lv_obj_set_style_text_font(labelSkip, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        }
    }
    if (labelChecking != NULL) {
        lv_label_set_text(labelChecking, textCheckingForUpdates[language]);
    }
}

void SelftestVersionCheckShowNew(int mode, const char *current, const char *version, const char *size, const char *news,
                                 int there)
{
    if (ui_Screen_SelftestVersionCheck == NULL) {
        return;
    }
    if (!isFirstStart || mode != 1) {
        return;
    }
    if (!checking) {
        return;
    }
    checking = 0;
    if (there != 0) {
        char line[100];
        logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestVersionCheck.c:546", "selftest version check has new version!");
        lv_obj_scroll_to(panelNews, 0, 0, LV_ANIM_OFF);
        if (news != NULL) {
            lv_label_set_text(labelNews, news);
        } else {
            lv_label_set_text(labelNews, "");
        }
        if (*current != '\0') {
            const char *number = current;
            if (*current == 'V' || *current == 'v') {
                number = &current[1];
            }
            sprintf(line, "%s:%s", textYourVersion[GetLanguage()], number);
            lv_label_set_text(labelVersion, line);
        }
        if (*version != '\0') {
            const char *number = version;
            if (*version == 'V' || *version == 'v') {
                number = &version[1];
            }
            sprintf(line, "%s:%s", textLatestVersion[GetLanguage()], number);
            lv_label_set_text(labelNewVersion, line);
        }
        if (*size != '\0') {
            float megabytes = (float)atoi(size);
            megabytes = (float)(megabytes / 1024.0 / 1024.0);
            if (megabytes < 0.1) {
                lv_obj_add_flag(labelSize, LV_OBJ_FLAG_HIDDEN);
            } else {
                lv_obj_clear_flag(labelSize, LV_OBJ_FLAG_HIDDEN);
            }
            char sizeText[32] = {0};
            snprintf(sizeText, sizeof(sizeText), "%.2fMB", megabytes);
            lv_label_set_text(labelSize, sizeText);
        }
        ShowState(3);
    } else {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestVersionCheck.c:598", "selftest version check not new version!");
        if (HasNetwork() && systemState.mqttState != 0) {
            ShowState(2);
        } else {
            ShowState(1);
        }
    }
}

static void CheckTimedOut(lv_timer_t *timer)
{
    (void)timer;
    if (checking) {
        checking = 0;
        ShowState(1);
    }
}

static void ShowState(int state)
{
    if (panelChecking == NULL || panelResult == NULL || panelNew == NULL) {
        return;
    }
    lv_obj_add_flag(panelChecking, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(panelResult, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(panelNew, LV_OBJ_FLAG_HIDDEN);
    PlayChecking(0);
    unsigned char language = GetLanguage();
    char path[256] = {0};
    lv_timer_t *timer;
    switch (state) {
    case 1:
        lv_obj_clear_flag(panelResult, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(labelTitle, textVersionChecking[language]);
        SetTitleFont(0);
        snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_ver_check_failed.png");
        lv_img_set_src(imageResult, path);
        lv_label_set_text(labelResult, textUpdateCheckFailed[language]);
        if (!HasNetwork()) {
            lv_label_set_text(labelReason, textYoureNotConnected[language]);
        } else {
            lv_label_set_text(labelReason, textCrealityCloudNotConnected[language]);
        }
        ShowNextText(textTryAgain[language]);
        ShowButtons(1, 1, 1);
        break;
    case 2:
        lv_obj_clear_flag(panelResult, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(labelTitle, textVersionChecking[language]);
        SetTitleFont(0);
        snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                 "img_version_check_success.png");
        lv_img_set_src(imageResult, path);
        lv_label_set_text(labelResult, textYouAreRunningTheLatestVersion[language]);
        lv_label_set_text_fmt(labelReason, "%s", GetSystemConfig().fwVersion);
        ShowNextText(textNext[language]);
        ShowButtons(1, 1, 0);
        break;
    case 3:
        lv_obj_clear_flag(panelNew, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(labelTitle, textNewPrinterVersionAvailable[language]);
        SetTitleFont(1);
        lv_obj_set_height(panelNews, 165);
        lv_obj_add_flag(labelProgress, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(barProgress, LV_OBJ_FLAG_HIDDEN);
        ShowNextText(textUpgrade[language]);
        ShowButtons(1, 1, 1);
        break;
    case 4:
        lv_obj_clear_flag(panelNew, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(labelTitle, textNewPrinterVersionAvailable[language]);
        SetTitleFont(1);
        lv_obj_set_height(panelNews, 115);
        lv_obj_clear_flag(labelProgress, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(barProgress, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(labelProgress, "");
        lv_bar_set_value(barProgress, 0, LV_ANIM_OFF);
        ShowNextText(textUpgrade[language]);
        ShowButtons(0, 0, 0);
        break;
    default:
        checking = 1;
        lv_obj_clear_flag(panelChecking, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(labelTitle, textVersionChecking[language]);
        SetTitleFont(0);
        PlayChecking(1);
        ShowNextText(textNext[language]);
        ShowButtons(1, 1, 0);
        EnterUpdatePage(1);
        timer = lv_timer_create(CheckTimedOut, 10000, NULL);
        lv_timer_set_repeat_count(timer, 1);
        break;
    }
    shownState = state;
}

void SelftestVersionCheckShowProgress(unsigned char state, const char *percent)
{
    if (ui_Screen_SelftestVersionCheck == NULL) {
        return;
    }
    if (!isFirstStart || state > 8) {
        return;
    }
    if (upgrading) {
        switch (state) {
        case 0:
            lv_label_set_text(labelProgress, textDownloadSuccessfully[GetLanguage()]);
            lv_obj_add_flag(barProgress, LV_OBJ_FLAG_HIDDEN);
            break;
        case 1:
            lv_label_set_text(labelProgress, textDownloading[GetLanguage()]);
            break;
        case 2:
            lv_label_set_text(labelProgress, textDownloadFailed[GetLanguage()]);
            ShowButtons(1, 1, 1);
            upgrading = 0;
            break;
        case 3:
            lv_label_set_text(labelProgress, textUnzippingCompleted[GetLanguage()]);
            break;
        case 4:
            lv_label_set_text(labelProgress, textUnzipping[GetLanguage()]);
            break;
        case 5:
            lv_label_set_text(labelProgress, textUnzipFailed[GetLanguage()]);
            ShowButtons(1, 1, 1);
            upgrading = 0;
            break;
        case 6:
            lv_label_set_text(labelProgress, textInstallationCompleted[GetLanguage()]);
            break;
        case 7:
            lv_label_set_text(labelProgress, textInstalling[GetLanguage()]);
            break;
        case 8:
            lv_label_set_text(labelProgress, textInstallationFailed[GetLanguage()]);
            ShowButtons(1, 1, 1);
            upgrading = 0;
            break;
        default:
            break;
        }
        logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestVersionCheck.c:757",
                 "selftest download flag:%d,upgrade_progress:%s.", state, percent);
        lv_bar_set_value(barProgress, atoi(percent), LV_ANIM_OFF);
    }
}

static void ShowButtons(char prev, char next, char skip)
{
    if (buttonPrev != NULL) {
        if (prev != 0) {
            lv_obj_clear_flag(buttonPrev, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(buttonPrev, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (buttonNext != NULL) {
        if (next != 0) {
            lv_obj_clear_flag(buttonNext, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(buttonNext, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (buttonSkip != NULL) {
        if (skip != 0) {
            lv_obj_clear_flag(buttonSkip, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(buttonSkip, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

static void ShowNextText(const char *text)
{
    if (labelNext != NULL && text != NULL) {
        lv_label_set_text(labelNext, text);
        FitLabel(labelNext, lv_font25.font, 0, 0, 220, 0);
        lv_obj_update_layout(buttonNext);
        FitButton(buttonNext, labelNext, 10, 0, 146, 60);
    }
}

static void PlayChecking(char play)
{
    if (gifChecking == NULL) {
        return;
    }
    if (play != 0) {
        ResumeGif(gifChecking);
    } else {
        PauseGif(gifChecking);
    }
}

static void SetTitleFont(char isNew)
{
    unsigned char language = GetLanguage();
    if (isNew != 0) {
        if (language == 3 || language == 5) {
            lv_obj_set_style_text_font(labelTitle, lv_font28.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        } else {
            lv_obj_set_style_text_font(labelTitle, lv_font30.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        }
    } else {
        lv_obj_set_style_text_font(labelTitle, lv_font30.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
}
