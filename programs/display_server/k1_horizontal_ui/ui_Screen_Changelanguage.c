/* The language.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_Changelanguage.c (0x62154-0x65710), 1:1 reference. GPLv3. */
#include "ui_Screen_Changelanguage.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "commu_thread.h"
#include "custom.h"
#include "FileManager.h"
#include "language.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "mystyle.h"
#include "ServerMessage.h"
#include "ShareState.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_Screen_Widgets.h"

#pragma GCC diagnostic ignored "-Wformat-truncation"

lv_obj_t *ui_Screen_Changelanguage;
static const char *names[11] = {"中文",      "English", "Deutsch", "Español", "Français", "Italiano",
                                "Português", "Русский", "Turkish", "日本語",  "한국어"};
static lv_timer_t *timerUsb;
static int chosen;
static char unusedFlag;
lv_obj_t *labelFrench;
lv_obj_t *buttonPortuguese;
lv_obj_t *labelEnglish;
lv_obj_t *labelKorean;
lv_obj_t *buttonRussian;
lv_obj_t *labelJapanese;
lv_obj_t *buttonKorean;
lv_obj_t *labelGerman;
lv_obj_t *buttonTurkish;
lv_obj_t *buttonJapanese;
lv_obj_t *labelRussian;
lv_obj_t *buttonOk;
lv_obj_t *labelChinese;
lv_obj_t *labelTurkish;
lv_obj_t *buttonGerman;
lv_obj_t *imageClose;
lv_obj_t *changelanguageLabelTitle;
lv_obj_t *buttonChinese;
lv_obj_t *labelItalian;
lv_obj_t *buttonSpanish;
lv_obj_t *labelOk;
lv_obj_t *buttonEnglish;
lv_obj_t *labelPortuguese;
lv_obj_t *buttonFrench;
lv_obj_t *labelSpanish;
lv_obj_t *buttonItalian;
lv_obj_t *buttonClose;

static void ui_event_language(lv_event_t *e);
static void ui_event_buttonClose(lv_event_t *e);
static void ui_event_buttonOk(lv_event_t *e);
static void ui_event_Screen_Changelanguage(lv_event_t *e);
static void MarkLanguage(unsigned char language);

/* A file of this name on the USB stick leaves the first start. */
static const char *GetSkipFirstStartMark(void)
{
    return "debugmode_JumpSelftest";
}

const char *GetFirstStartMark(void)
{
    return "debugmode_SelftestFireware";
}

void ui_Screen_Changelanguage_screen_init(void)
{
    ui_Screen_Changelanguage = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_Screen_Changelanguage, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(ui_Screen_Changelanguage, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_Screen_Changelanguage, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonClose = lv_btn_create(ui_Screen_Changelanguage);
    lv_obj_set_width(buttonClose, 120);
    lv_obj_set_height(buttonClose, 50);
    lv_obj_set_x(buttonClose, 0);
    lv_obj_set_y(buttonClose, 10);
    lv_obj_set_align(buttonClose, LV_ALIGN_TOP_RIGHT);
    lv_obj_add_flag(buttonClose, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonClose, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonClose, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonClose, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonClose, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonClose, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonClose, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageClose = lv_img_create(buttonClose);
    lv_obj_set_width(imageClose, 23);
    lv_obj_set_height(imageClose, 23);
    lv_obj_set_x(imageClose, 0);
    lv_obj_set_y(imageClose, 0);
    lv_obj_set_align(imageClose, LV_ALIGN_RIGHT_MID);
    lv_obj_clear_flag(imageClose, LV_OBJ_FLAG_SCROLLABLE);
    lv_img_set_src(imageClose, &ui_img_shared_23x23);
    changelanguageLabelTitle = lv_label_create(ui_Screen_Changelanguage);
    lv_obj_set_width(changelanguageLabelTitle, 400);
    lv_obj_set_height(changelanguageLabelTitle, 32);
    lv_obj_set_x(changelanguageLabelTitle, 200);
    lv_obj_set_y(changelanguageLabelTitle, 20);
    lv_obj_set_align(changelanguageLabelTitle, LV_ALIGN_TOP_LEFT);
    lv_label_set_text(changelanguageLabelTitle, textLanguage[GetLanguage()]);
    lv_obj_set_style_text_color(changelanguageLabelTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(changelanguageLabelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(changelanguageLabelTitle, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(changelanguageLabelTitle, lv_font32.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonChinese = lv_btn_create(ui_Screen_Changelanguage);
    lv_obj_set_width(buttonChinese, 175);
    lv_obj_set_height(buttonChinese, 90);
    lv_obj_set_x(buttonChinese, 20);
    lv_obj_set_y(buttonChinese, 73);
    lv_obj_add_flag(buttonChinese, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonChinese, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonChinese, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonChinese, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonChinese, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonChinese, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(buttonChinese, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonChinese, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonChinese, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonChinese, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    unsigned char i = 0;
    labelChinese = lv_label_create(buttonChinese);
    lv_obj_set_width(labelChinese, LV_SIZE_CONTENT);
    lv_obj_set_height(labelChinese, LV_SIZE_CONTENT);
    lv_obj_set_align(labelChinese, LV_ALIGN_CENTER);
    lv_label_set_text(labelChinese, names[i++]);
    lv_obj_set_style_text_color(labelChinese, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelChinese, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelChinese, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelChinese, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonEnglish = lv_btn_create(ui_Screen_Changelanguage);
    lv_obj_set_width(buttonEnglish, 175);
    lv_obj_set_height(buttonEnglish, 90);
    lv_obj_set_x(buttonEnglish, 215);
    lv_obj_set_y(buttonEnglish, 73);
    lv_obj_add_flag(buttonEnglish, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonEnglish, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonEnglish, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonEnglish, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonEnglish, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonEnglish, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(buttonEnglish, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonEnglish, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonEnglish, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonEnglish, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelEnglish = lv_label_create(buttonEnglish);
    lv_obj_set_width(labelEnglish, LV_SIZE_CONTENT);
    lv_obj_set_height(labelEnglish, LV_SIZE_CONTENT);
    lv_obj_set_align(labelEnglish, LV_ALIGN_CENTER);
    lv_label_set_text(labelEnglish, names[i++]);
    lv_obj_set_style_text_color(labelEnglish, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelEnglish, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelEnglish, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelEnglish, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonGerman = lv_btn_create(ui_Screen_Changelanguage);
    lv_obj_set_width(buttonGerman, 175);
    lv_obj_set_height(buttonGerman, 90);
    lv_obj_set_x(buttonGerman, 410);
    lv_obj_set_y(buttonGerman, 73);
    lv_obj_add_flag(buttonGerman, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonGerman, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonGerman, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonGerman, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonGerman, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonGerman, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(buttonGerman, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonGerman, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonGerman, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonGerman, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelGerman = lv_label_create(buttonGerman);
    lv_obj_set_width(labelGerman, LV_SIZE_CONTENT);
    lv_obj_set_height(labelGerman, LV_SIZE_CONTENT);
    lv_obj_set_align(labelGerman, LV_ALIGN_CENTER);
    lv_label_set_text(labelGerman, names[i++]);
    lv_obj_set_style_text_color(labelGerman, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelGerman, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelGerman, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelGerman, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonSpanish = lv_btn_create(ui_Screen_Changelanguage);
    lv_obj_set_width(buttonSpanish, 175);
    lv_obj_set_height(buttonSpanish, 90);
    lv_obj_set_x(buttonSpanish, 605);
    lv_obj_set_y(buttonSpanish, 73);
    lv_obj_add_flag(buttonSpanish, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonSpanish, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonSpanish, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonSpanish, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonSpanish, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonSpanish, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(buttonSpanish, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonSpanish, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonSpanish, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonSpanish, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelSpanish = lv_label_create(buttonSpanish);
    lv_obj_set_width(labelSpanish, LV_SIZE_CONTENT);
    lv_obj_set_height(labelSpanish, LV_SIZE_CONTENT);
    lv_obj_set_align(labelSpanish, LV_ALIGN_CENTER);
    lv_label_set_text(labelSpanish, names[i++]);
    lv_obj_set_style_text_color(labelSpanish, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelSpanish, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelSpanish, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelSpanish, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonFrench = lv_btn_create(ui_Screen_Changelanguage);
    lv_obj_set_width(buttonFrench, 175);
    lv_obj_set_height(buttonFrench, 90);
    lv_obj_set_x(buttonFrench, 20);
    lv_obj_set_y(buttonFrench, 181);
    lv_obj_add_flag(buttonFrench, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonFrench, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonFrench, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonFrench, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonFrench, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonFrench, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(buttonFrench, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonFrench, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonFrench, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonFrench, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelFrench = lv_label_create(buttonFrench);
    lv_obj_set_width(labelFrench, LV_SIZE_CONTENT);
    lv_obj_set_height(labelFrench, LV_SIZE_CONTENT);
    lv_obj_set_align(labelFrench, LV_ALIGN_CENTER);
    lv_label_set_text(labelFrench, names[i++]);
    lv_obj_set_style_text_color(labelFrench, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelFrench, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelFrench, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelFrench, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonItalian = lv_btn_create(ui_Screen_Changelanguage);
    lv_obj_set_width(buttonItalian, 175);
    lv_obj_set_height(buttonItalian, 90);
    lv_obj_set_x(buttonItalian, 215);
    lv_obj_set_y(buttonItalian, 181);
    lv_obj_add_flag(buttonItalian, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonItalian, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonItalian, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonItalian, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonItalian, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonItalian, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(buttonItalian, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonItalian, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonItalian, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonItalian, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelItalian = lv_label_create(buttonItalian);
    lv_obj_set_width(labelItalian, LV_SIZE_CONTENT);
    lv_obj_set_height(labelItalian, LV_SIZE_CONTENT);
    lv_obj_set_align(labelItalian, LV_ALIGN_CENTER);
    lv_label_set_text(labelItalian, names[i++]);
    lv_obj_set_style_text_color(labelItalian, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelItalian, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelItalian, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelItalian, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonPortuguese = lv_btn_create(ui_Screen_Changelanguage);
    lv_obj_set_width(buttonPortuguese, 175);
    lv_obj_set_height(buttonPortuguese, 90);
    lv_obj_set_x(buttonPortuguese, 410);
    lv_obj_set_y(buttonPortuguese, 181);
    lv_obj_add_flag(buttonPortuguese, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonPortuguese, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonPortuguese, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonPortuguese, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonPortuguese, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonPortuguese, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(buttonPortuguese, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonPortuguese, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonPortuguese, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonPortuguese, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelPortuguese = lv_label_create(buttonPortuguese);
    lv_obj_set_width(labelPortuguese, LV_SIZE_CONTENT);
    lv_obj_set_height(labelPortuguese, LV_SIZE_CONTENT);
    lv_obj_set_align(labelPortuguese, LV_ALIGN_CENTER);
    lv_label_set_text(labelPortuguese, names[i++]);
    lv_obj_set_style_text_color(labelPortuguese, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelPortuguese, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelPortuguese, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelPortuguese, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonRussian = lv_btn_create(ui_Screen_Changelanguage);
    lv_obj_set_width(buttonRussian, 175);
    lv_obj_set_height(buttonRussian, 90);
    lv_obj_set_x(buttonRussian, 605);
    lv_obj_set_y(buttonRussian, 181);
    lv_obj_add_flag(buttonRussian, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonRussian, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonRussian, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonRussian, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonRussian, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonRussian, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(buttonRussian, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonRussian, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonRussian, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonRussian, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelRussian = lv_label_create(buttonRussian);
    lv_obj_set_width(labelRussian, LV_SIZE_CONTENT);
    lv_obj_set_height(labelRussian, LV_SIZE_CONTENT);
    lv_obj_set_align(labelRussian, LV_ALIGN_CENTER);
    lv_label_set_text(labelRussian, names[i++]);
    lv_obj_set_style_text_color(labelRussian, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelRussian, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelRussian, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelRussian, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonTurkish = lv_btn_create(ui_Screen_Changelanguage);
    lv_obj_set_width(buttonTurkish, 175);
    lv_obj_set_height(buttonTurkish, 90);
    lv_obj_set_x(buttonTurkish, 20);
    lv_obj_set_y(buttonTurkish, 289);
    lv_obj_add_flag(buttonTurkish, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonTurkish, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonTurkish, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonTurkish, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonTurkish, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonTurkish, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(buttonTurkish, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonTurkish, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonTurkish, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonTurkish, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelTurkish = lv_label_create(buttonTurkish);
    lv_obj_set_width(labelTurkish, LV_SIZE_CONTENT);
    lv_obj_set_height(labelTurkish, LV_SIZE_CONTENT);
    lv_obj_set_align(labelTurkish, LV_ALIGN_CENTER);
    lv_label_set_text(labelTurkish, names[i++]);
    lv_obj_set_style_text_color(labelTurkish, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelTurkish, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelTurkish, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelTurkish, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonJapanese = lv_btn_create(ui_Screen_Changelanguage);
    lv_obj_set_width(buttonJapanese, 175);
    lv_obj_set_height(buttonJapanese, 90);
    lv_obj_set_x(buttonJapanese, 215);
    lv_obj_set_y(buttonJapanese, 289);
    lv_obj_add_flag(buttonJapanese, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonJapanese, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonJapanese, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonJapanese, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonJapanese, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonJapanese, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(buttonJapanese, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonJapanese, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonJapanese, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonJapanese, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelJapanese = lv_label_create(buttonJapanese);
    lv_obj_set_width(labelJapanese, LV_SIZE_CONTENT);
    lv_obj_set_height(labelJapanese, LV_SIZE_CONTENT);
    lv_obj_set_align(labelJapanese, LV_ALIGN_CENTER);
    lv_label_set_text(labelJapanese, names[i++]);
    lv_obj_set_style_text_color(labelJapanese, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelJapanese, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelJapanese, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelJapanese, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonKorean = lv_btn_create(ui_Screen_Changelanguage);
    lv_obj_set_width(buttonKorean, 175);
    lv_obj_set_height(buttonKorean, 90);
    lv_obj_align_to(buttonKorean, buttonJapanese, LV_ALIGN_OUT_RIGHT_MID, 20, 0);
    lv_obj_add_flag(buttonKorean, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonKorean, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonKorean, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonKorean, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonKorean, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonKorean, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(buttonKorean, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonKorean, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonKorean, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonKorean, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelKorean = lv_label_create(buttonKorean);
    lv_obj_set_width(labelKorean, LV_SIZE_CONTENT);
    lv_obj_set_height(labelKorean, LV_SIZE_CONTENT);
    lv_obj_set_align(labelKorean, LV_ALIGN_CENTER);
    lv_label_set_text(labelKorean, names[i++]);
    lv_obj_set_style_text_color(labelKorean, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelKorean, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelKorean, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelKorean, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonOk = lv_btn_create(ui_Screen_Changelanguage);
    lv_obj_set_width(buttonOk, 146);
    lv_obj_set_height(buttonOk, 60);
    lv_obj_set_x(buttonOk, 328);
    lv_obj_set_y(buttonOk, 400);
    lv_obj_add_flag(buttonOk, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonOk, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonOk, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonOk, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonOk, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonOk, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonOk, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelOk = lv_label_create(buttonOk);
    lv_obj_set_width(labelOk, 146);
    lv_obj_set_height(labelOk, 30);
    lv_obj_set_align(labelOk, LV_ALIGN_CENTER);
    lv_label_set_text(labelOk, textOK_2[GetLanguage()]);
    lv_obj_set_style_text_align(labelOk, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelOk, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(buttonChinese, ui_event_language, LV_EVENT_ALL, "0");
    lv_obj_add_event_cb(buttonEnglish, ui_event_language, LV_EVENT_ALL, "1");
    lv_obj_add_event_cb(buttonGerman, ui_event_language, LV_EVENT_ALL, "2");
    lv_obj_add_event_cb(buttonSpanish, ui_event_language, LV_EVENT_ALL, "3");
    lv_obj_add_event_cb(buttonFrench, ui_event_language, LV_EVENT_ALL, "4");
    lv_obj_add_event_cb(buttonItalian, ui_event_language, LV_EVENT_ALL, "5");
    lv_obj_add_event_cb(buttonPortuguese, ui_event_language, LV_EVENT_ALL, "6");
    lv_obj_add_event_cb(buttonRussian, ui_event_language, LV_EVENT_ALL, "7");
    lv_obj_add_event_cb(buttonTurkish, ui_event_language, LV_EVENT_ALL, "8");
    lv_obj_add_event_cb(buttonJapanese, ui_event_language, LV_EVENT_ALL, "9");
    lv_obj_add_event_cb(buttonKorean, ui_event_language, LV_EVENT_ALL, "A");
    lv_obj_add_event_cb(buttonClose, ui_event_buttonClose, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonOk, ui_event_buttonOk, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_Screen_Changelanguage, ui_event_Screen_Changelanguage, LV_EVENT_ALL, NULL);
}

static void ui_event_language(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        const char *digit = lv_event_get_user_data(e);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Changelanguage.c:431", "change language btn clicked,:%s", digit);
        if (digit != NULL) {
            int language = 0;
            switch (*digit) {
            case '0':
                language = 0;
                break;
            case '1':
                language = 1;
                break;
            case '2':
                language = 2;
                break;
            case '3':
                language = 3;
                break;
            case '4':
                language = 4;
                break;
            case '5':
                language = 5;
                break;
            case '6':
                language = 6;
                break;
            case '7':
                language = 7;
                break;
            case '8':
                language = 8;
                break;
            case '9':
                language = 9;
                break;
            case 'A':
                language = 10;
                break;
            default:
                language = 0;
                break;
            }
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Changelanguage.c:465", "change lanicked,:%d", language);
            chosen = language;
            MarkLanguage(language);
        }
    }
}

static void ui_event_buttonClose(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED)
        ChangePage(PAGE_SETTINGS);
}

static void ui_event_buttonOk(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ShowWaiting(true);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Changelanguage.c:485", "change language :%d", chosen);
        if (chosen >= 0 && chosen <= 10) {
            CmdSetLanguage(chosen);
        } else {
            CmdSetLanguage(0);
        }
    }
}

static void CheckUsbMarks(lv_timer_t *timer)
{
    LV_UNUSED(timer);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Changelanguage.c:495", "check the udisk exist.");
    if (systemState.udisk) {
        char path[256] = {0};
        DeviceState state = GetDeviceState();
        snprintf(path, sizeof(path), "%s/%s", state.udiskPath, GetFirstStartMark());
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Changelanguage.c:500", "the path %s", path);
        if (access(path, F_OK) == 0) {
            ChangePage(PAGE_SELFTEST_ALL);
            return;
        }
        memset(path, 0, sizeof(path));
        DeviceState state2 = GetDeviceState();
        snprintf(path, sizeof(path), "%s/%s", state2.udiskPath, GetSkipFirstStartMark());
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Changelanguage.c:509", "the path %s", path);
        if (access(path, F_OK) == 0)
            ChangePage(PAGE_PRINT_HOME);
    }
}

static void ui_event_Screen_Changelanguage(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SCREEN_LOADED) {
        chosen = GetLanguage();
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Changelanguage.c:523", "load the changelanguage. index : %d", chosen);
        ChangelanguageShowLanguage();
        MarkLanguage(chosen);
        if (isFirstStart) {
            lv_obj_add_flag(buttonClose, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(labelOk, textNext[chosen]);
            timerUsb = lv_timer_create(CheckUsbMarks, 3000, NULL);
        } else {
            lv_obj_clear_flag(buttonClose, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(labelOk, textOK_2[chosen]);
        }
        /* the compiler drops the last comparison: 1018 is a guess */
        if (deviceModel == 1013 || deviceModel == 1015 || deviceModel == 1014 || deviceModel == 1018) {
        }
        if (deviceModel == 1017) {
            lv_obj_add_flag(buttonEnglish, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(buttonGerman, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(buttonSpanish, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(buttonFrench, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(buttonItalian, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(buttonPortuguese, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(buttonRussian, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(buttonTurkish, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(buttonJapanese, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(buttonKorean, LV_OBJ_FLAG_HIDDEN);
            lv_obj_align(buttonChinese, LV_ALIGN_TOP_MID, 0, 180);
        }
    } else if (code == LV_EVENT_SCREEN_UNLOADED) {
        if (isFirstStart) {
            lv_timer_set_repeat_count(timerUsb, 0);
            timerUsb = NULL;
        }
        unusedFlag = 0;
    }
}

static void MarkLanguage(unsigned char language)
{
    lv_obj_set_style_border_width(buttonChinese, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonEnglish, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonGerman, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonSpanish, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonFrench, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonItalian, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonPortuguese, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonRussian, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonTurkish, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonJapanese, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonKorean, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    switch (language) {
    case 0:
        lv_obj_set_style_border_width(buttonChinese, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
        break;
    case 1:
        lv_obj_set_style_border_width(buttonEnglish, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
        break;
    case 2:
        lv_obj_set_style_border_width(buttonGerman, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
        break;
    case 3:
        lv_obj_set_style_border_width(buttonSpanish, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
        break;
    case 4:
        lv_obj_set_style_border_width(buttonFrench, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
        break;
    case 5:
        lv_obj_set_style_border_width(buttonItalian, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
        break;
    case 6:
        lv_obj_set_style_border_width(buttonPortuguese, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
        break;
    case 7:
        lv_obj_set_style_border_width(buttonRussian, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
        break;
    case 8:
        lv_obj_set_style_border_width(buttonTurkish, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
        break;
    case 9:
        lv_obj_set_style_border_width(buttonJapanese, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
        break;
    case 10:
        lv_obj_set_style_border_width(buttonKorean, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
        break;
    default:
        lv_obj_set_style_border_width(buttonChinese, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
        break;
    }
    if (changelanguageLabelTitle != NULL)
        lv_label_set_text(changelanguageLabelTitle, textLanguage[language]);
    if (labelOk != NULL) {
        if (isFirstStart) {
            lv_label_set_text(labelOk, textNext[language]);
        } else {
            lv_label_set_text(labelOk, textOK_2[language]);
        }
    }
}

const char *ChangelanguageGetName(signed char language)
{
    if ((unsigned int)currentLanguage > 10)
        return NULL;
    MarkLanguage(language);
    chosen = language;
    return names[language];
}

void ChangelanguageShowLanguage(void)
{
    if (changelanguageLabelTitle != NULL)
        lv_label_set_text(changelanguageLabelTitle, textLanguage[GetLanguage()]);
    if (labelOk != NULL) {
        if (isFirstStart) {
            lv_label_set_text(labelOk, textNext[GetLanguage()]);
        } else {
            lv_label_set_text(labelOk, textOK_2[GetLanguage()]);
        }
    }
}

static void LeavePage(lv_timer_t *timer)
{
    LV_UNUSED(timer);
    ShowWaiting(false);
    if (isFirstStart) {
        ChangePage(PAGE_SELFTEST_SCREWS);
    } else {
        ChangePage(PAGE_SETTINGS);
    }
}

void ChangelanguageDone(unsigned char language)
{
    LV_UNUSED(language);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Changelanguage.c:672", "change end");
    lv_timer_t *timer = lv_timer_create(LeavePage, 200, NULL);
    lv_timer_set_repeat_count(timer, 1);
}

void StartBeltTest(void)
{
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Changelanguage.c:680", "machine belt mode start");
    char cmd[256] = {0};
    snprintf(cmd, sizeof(cmd), "touch %s && sync", FileManagerGetTmpMachineBeltTestPath());
    system(cmd);
    FactoryTestControl(2);
}
