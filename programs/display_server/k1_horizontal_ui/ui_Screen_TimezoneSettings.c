/* The time zone.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_TimezoneSettings.c (0xf9b3c-0xfb290), 1:1 reference. GPLv3. */
#include "ui_Screen_TimezoneSettings.h"

#include <stdio.h>
#include <string.h>

#include "commu_thread.h"
#include "custom.h"
#include "language.h"
#include "logc.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui.h"

/* A line of the list. */
typedef struct {
    lv_obj_t *panel;
    lv_obj_t *checkbox;
    lv_obj_t *image;
    int index;
} TimezoneRow;
#pragma GCC diagnostic ignored "-Wformat-truncation"

lv_obj_t *ui_Screen_TimezoneSettings;
static const char *chineseNames[37] = {"UTC-12:00（IDLW — 国际换日线）",
                                       "UTC-11:00 （SST — 美属萨摩亚标准时间）",
                                       "UTC-10:00（HST — 夏威夷-阿留申标准时间）",
                                       "UTC-9:30（MIT — 马克萨斯群岛标准时间）",
                                       "UTC-9:00（AKST — 阿拉斯加标准时间）",
                                       "UTC-8:00（PST — 太平洋标准时间）",
                                       "UTC-7:00（MST — 北美山区标准时间）",
                                       "UTC-6:00（CST — 北美中部标准时间）",
                                       "UTC-5:00（EST — 北美东部标准时间）",
                                       "UTC-4:00（AST — 大西洋标准时间）",
                                       "UTC-3:30（NST — 纽芬兰岛标准时间）",
                                       "UTC-3:00（BRT — 巴西利亚标准时间）",
                                       "UTC-2:00（FNT — 费尔南多·迪诺罗尼亚群岛标准时间）",
                                       "UTC-1:00（CVT — 佛得角标准时间）",
                                       "UTC（WET — 欧洲西部时区，GMT - 格林威治标准时间）",
                                       "UTC+1:00（CET — 欧洲中部时区）",
                                       "UTC+2:00（EET — 欧洲东部时区）",
                                       "UTC+3:00（MSK — 莫斯科时区）",
                                       "UTC+3:30（IRST — 伊朗标准时间）",
                                       "UTC+4:00（GST — 海湾标准时间）",
                                       "UTC+4:30（AFT — 阿富汗标准时间）",
                                       "UTC+5:00（PKT — 巴基斯坦标准时间）",
                                       "UTC+5:30（IST — 印度标准时间）",
                                       "UTC+5:45（NPT — 尼泊尔标准时间）",
                                       "UTC+6:00（BHT — 孟加拉标准时间）",
                                       "UTC+6:30（MMT — 缅甸标准时间）",
                                       "UTC+7:00（ICT — 中南半岛标准时间）",
                                       "UTC+8:00（CT/CST — 中国标准时间）",
                                       "UTC+9:00（JST — 日本标准时间）",
                                       "UTC+9:30（ACST — 澳洲中部标准时间）",
                                       "UTC+10:00（AEST — 澳洲东部标准时间）",
                                       "UTC+10:30（LHST — 豪勋爵群岛标准时间）",
                                       "UTC+11:00（VUT — 瓦努阿图标准时间）",
                                       "UTC+12:00（NZST — 纽西兰标准时间）",
                                       "UTC+12:45（CHAST — 查塔姆群岛标准时间）",
                                       "UTC+13:00（PHOT — 菲尼克斯群岛标准时间）",
                                       "UTC+14:00（LINT — 莱恩群岛标准时间）"};
static const char *names[37] = {
    "(UTC-12:00) IDLW", "(UTC-11:00) SST",  "(UTC-10:00) HST",     "(UTC-9:30) MIT",   "(UTC-9:00) AKST",
    "(UTC-8:00) PST",   "(UTC-7:00) MST",   "(UTC-6:00) CST",      "(UTC-5:00) EST",   "(UTC-4:00) AST",
    "(UTC-3:30) NST",   "(UTC-3:00) BRT",   "(UTC-2:00) FNT",      "(UTC-1:00) CVT",   "(UTC) WET",
    "(UTC+1:00) CET",   "(UTC+2:00) EET",   "(UTC+3:00) MSK",      "(UTC+3:30) IRST",  "(UTC+4:00) GST",
    "(UTC+4:30) AFT",   "(UTC+5:00) PKT",   "(UTC+5:30) IST",      "(UTC+5:45) NPT",   "(UTC+6:00) BHT",
    "(UTC+6:30) MMT",   "(UTC+7:00) ICT",   "(UTC+8:00) CT / CST", "(UTC+9:00) JST",   "(UTC+9:30) ACST",
    "(UTC+10:00) AEST", "(UTC+10:30) LHST", "(UTC+11:00) VUT",     "(UTC+12:00) NZST", "(UTC+12:45) CHAST",
    "(UTC+13:00) PHOT", "(UTC+14:00) LINT"};
/* as the printer keeps it */
static const char *zones[37] = {
    "UTC-12:00(IDLW)", "UTC-11:00(SST)",  "UTC-10:00(HST)", "UTC-09:30(MIT)",    "UTC-09:00(AKST)",  "UTC-08:00(PST)",
    "UTC-07:00(MST)",  "UTC-06:00(CST)",  "UTC-05:00(EST)", "UTC-04:00(AST)",    "UTC-03:30(NST)",   "UTC-03:00(BRT)",
    "UTC-02:00(FNT)",  "UTC-01:00(CVT)",  "UTC+00:00(WET)", "UTC+01:00(CET)",    "UTC+02:00(EET)",   "UTC+03:00(MSK)",
    "UTC+03:30(IRST)", "UTC+04:00(GST)",  "UTC+04:30(AFT)", "UTC+05:00(PKT)",    "UTC+05:30(IST)",   "UTC+05:45(NPT)",
    "UTC+06:00(BHT)",  "UTC+06:30(MMT)",  "UTC+07:00(ICT)", "UTC+08:00(CT/CST)", "UTC+09:00(JST)",   "UTC+09:30(ACST)",
    "UTC+10:00(AEST)", "UTC+10:30(LHST)", "UTC+11:00(VUT)", "UTC+12:00(NZST)",   "UTC+12:45(CHAST)", "UTC+13:00(PHOT)",
    "UTC+14:00(LINT)"};
static char isFirstLoad = 1;
static lv_style_t styleIndicator;
static lv_style_t styleChecked;
lv_obj_t *timezoneSettingsLabelPrev;
lv_obj_t *panelList;
lv_obj_t *timezoneSettingsLabelTitle;
lv_obj_t *timezoneSettingsButtonPrev;
TimezoneRow *chosenRow;
lv_obj_t *timezoneSettingsPanelBody;
lv_obj_t *timezoneSettingsButtonNext;
TimezoneRow *rows[37];
lv_obj_t *timezoneSettingsLabelNext;
lv_obj_t *imageShade;

static void ui_event_row(lv_event_t *e);
static void ui_event_buttonPrev(lv_event_t *e);
static void ui_event_buttonNext(lv_event_t *e);
static void ui_event_Screen_TimezoneSettings(lv_event_t *e);
static const char *ZoneAt(unsigned char index);
static unsigned char FindZone(const char *text);

static TimezoneRow *CreateRow(lv_obj_t *parent, const char *text, lv_align_t align, lv_coord_t x, lv_coord_t y,
                              unsigned int index)
{
    TimezoneRow *row = lv_mem_alloc(sizeof(TimezoneRow));
    if (row == NULL)
        return NULL;
    lv_obj_t *panel = lv_obj_create(parent);
    lv_obj_set_width(panel, 800);
    lv_obj_set_height(panel, 40);
    lv_obj_align(panel, align, x, y);
    lv_obj_add_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *checkbox = lv_checkbox_create(panel);
    lv_checkbox_set_text(checkbox, text);
    lv_obj_add_flag(checkbox, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_set_width(checkbox, LV_SIZE_CONTENT);
    lv_obj_set_height(checkbox, LV_SIZE_CONTENT);
    lv_obj_set_x(checkbox, 32);
    lv_obj_set_y(checkbox, 0);
    lv_obj_set_align(checkbox, LV_ALIGN_LEFT_MID);
    lv_obj_add_flag(checkbox, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_text_color(checkbox, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(checkbox, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(checkbox, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_text_opa(checkbox, 255, LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_text_font(checkbox, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_width(checkbox, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(checkbox, LV_RADIUS_CIRCLE, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(checkbox, lv_color_hex(0x000000), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(checkbox, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(checkbox, lv_color_hex(0x50555F), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(checkbox, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(checkbox, LV_RADIUS_CIRCLE, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(checkbox, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(checkbox, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_color(checkbox, lv_color_hex(0x50555F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_opa(checkbox, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_width(checkbox, 4, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_img_src(checkbox, NULL, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_t *image = lv_img_create(panel);
    lv_img_set_src(image, &ui_img_TimezoneSettings_26x16);
    lv_obj_set_width(image, LV_SIZE_CONTENT);
    lv_obj_set_height(image, LV_SIZE_CONTENT);
    lv_obj_align(image, LV_ALIGN_LEFT_MID, 743, 0);
    lv_obj_add_flag(image, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(image, LV_OBJ_FLAG_SCROLLABLE);
    row->panel = panel;
    row->checkbox = checkbox;
    row->image = image;
    row->index = index;
    lv_obj_add_event_cb(checkbox, ui_event_row, LV_EVENT_ALL, row);
    return row;
}

void ui_Screen_TimezoneSettings_screen_init(void)
{
    ui_Screen_TimezoneSettings = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_Screen_TimezoneSettings, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(ui_Screen_TimezoneSettings, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_Screen_TimezoneSettings, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    timezoneSettingsPanelBody = lv_obj_create(ui_Screen_TimezoneSettings);
    lv_obj_set_width(timezoneSettingsPanelBody, 800);
    lv_obj_set_height(timezoneSettingsPanelBody, 480);
    lv_obj_set_align(timezoneSettingsPanelBody, LV_ALIGN_TOP_MID);
    lv_obj_clear_flag(timezoneSettingsPanelBody, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(timezoneSettingsPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(timezoneSettingsPanelBody, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(timezoneSettingsPanelBody, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(timezoneSettingsPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(timezoneSettingsPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(timezoneSettingsPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(timezoneSettingsPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(timezoneSettingsPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelList = lv_obj_create(timezoneSettingsPanelBody);
    lv_obj_set_width(panelList, 800);
    lv_obj_set_height(panelList, 288);
    lv_obj_set_x(panelList, 0);
    lv_obj_set_y(panelList, 72);
    lv_obj_add_flag(panelList, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelList, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelList, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelList, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelList, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelList, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelList, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelList, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelList, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_style_init(&styleIndicator);
    lv_style_set_radius(&styleIndicator, LV_RADIUS_CIRCLE);
    lv_style_init(&styleChecked);
    lv_style_set_bg_img_src(&styleChecked, NULL);
    for (int i = 0; i <= 36; i++)
        rows[i] = CreateRow(panelList, chineseNames[i], LV_ALIGN_TOP_LEFT, 0, i * 52, i);
    timezoneSettingsLabelTitle = lv_label_create(timezoneSettingsPanelBody);
    lv_obj_set_width(timezoneSettingsLabelTitle, LV_SIZE_CONTENT);
    lv_obj_set_height(timezoneSettingsLabelTitle, LV_SIZE_CONTENT);
    lv_obj_set_x(timezoneSettingsLabelTitle, 0);
    lv_obj_set_y(timezoneSettingsLabelTitle, 20);
    lv_obj_set_align(timezoneSettingsLabelTitle, LV_ALIGN_TOP_MID);
    lv_label_set_text(timezoneSettingsLabelTitle, "时区设置");
    lv_obj_set_style_text_color(timezoneSettingsLabelTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(timezoneSettingsLabelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(timezoneSettingsLabelTitle, lv_font32.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageShade = lv_img_create(timezoneSettingsPanelBody);
    lv_img_set_src(imageShade, &ui_img_TimezoneSettings_800x51);
    lv_obj_set_width(imageShade, LV_SIZE_CONTENT);
    lv_obj_set_height(imageShade, LV_SIZE_CONTENT);
    lv_obj_set_x(imageShade, 0);
    lv_obj_set_y(imageShade, 323);
    lv_obj_add_flag(imageShade, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageShade, LV_OBJ_FLAG_SCROLLABLE);
    timezoneSettingsButtonPrev = lv_btn_create(timezoneSettingsPanelBody);
    lv_obj_set_width(timezoneSettingsButtonPrev, 146);
    lv_obj_set_height(timezoneSettingsButtonPrev, 60);
    lv_obj_set_x(timezoneSettingsButtonPrev, 200);
    lv_obj_set_y(timezoneSettingsButtonPrev, 400);
    lv_obj_set_align(timezoneSettingsButtonPrev, LV_ALIGN_TOP_LEFT);
    lv_obj_add_flag(timezoneSettingsButtonPrev, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(timezoneSettingsButtonPrev, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(timezoneSettingsButtonPrev, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(timezoneSettingsButtonPrev, lv_color_hex(0x50535A), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(timezoneSettingsButtonPrev, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(timezoneSettingsButtonPrev, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(timezoneSettingsButtonPrev, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(timezoneSettingsButtonPrev, ui_event_buttonPrev, LV_EVENT_ALL, NULL);
    timezoneSettingsLabelPrev = lv_label_create(timezoneSettingsButtonPrev);
    lv_obj_set_width(timezoneSettingsLabelPrev, LV_SIZE_CONTENT);
    lv_obj_set_height(timezoneSettingsLabelPrev, LV_SIZE_CONTENT);
    lv_obj_set_align(timezoneSettingsLabelPrev, LV_ALIGN_CENTER);
    lv_label_set_text(timezoneSettingsLabelPrev, "上一步");
    lv_obj_set_style_text_font(timezoneSettingsLabelPrev, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    timezoneSettingsButtonNext = lv_btn_create(timezoneSettingsPanelBody);
    lv_obj_set_width(timezoneSettingsButtonNext, 146);
    lv_obj_set_height(timezoneSettingsButtonNext, 60);
    lv_obj_set_x(timezoneSettingsButtonNext, -200);
    lv_obj_set_y(timezoneSettingsButtonNext, 400);
    lv_obj_set_align(timezoneSettingsButtonNext, LV_ALIGN_TOP_RIGHT);
    lv_obj_add_flag(timezoneSettingsButtonNext, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(timezoneSettingsButtonNext, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(timezoneSettingsButtonNext, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(timezoneSettingsButtonNext, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(timezoneSettingsButtonNext, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(timezoneSettingsButtonNext, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(timezoneSettingsButtonNext, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(timezoneSettingsButtonNext, ui_event_buttonNext, LV_EVENT_ALL, NULL);
    timezoneSettingsLabelNext = lv_label_create(timezoneSettingsButtonNext);
    lv_obj_set_width(timezoneSettingsLabelNext, LV_SIZE_CONTENT);
    lv_obj_set_height(timezoneSettingsLabelNext, LV_SIZE_CONTENT);
    lv_obj_set_align(timezoneSettingsLabelNext, LV_ALIGN_CENTER);
    lv_label_set_text(timezoneSettingsLabelNext, "下一步");
    lv_obj_set_style_text_font(timezoneSettingsLabelNext, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(ui_Screen_TimezoneSettings, ui_event_Screen_TimezoneSettings, LV_EVENT_ALL, NULL);
}

static void ui_event_row(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    TimezoneRow *row = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        if (row == chosenRow) {
            lv_obj_add_state(row->checkbox, LV_STATE_CHECKED);
            lv_obj_clear_flag(row->image, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_clear_state(row->checkbox, LV_STATE_CHECKED);
            lv_obj_add_flag(row->image, LV_OBJ_FLAG_HIDDEN);
            logcImpl(1, "k1_horizontal_ui/ui_Screen_TimezoneSettings.c:372", "timezone_value index: %d", row->index);
            const char *zone = ZoneAt(row->index);
            if (zone == NULL)
                return;
            char text[100] = {0};
            sscanf(zone, "%[^(]", text);
            logcImpl(1, "k1_horizontal_ui/ui_Screen_TimezoneSettings.c:379", "timezone_txt:%s", text);
            char command[100] = {0};
            snprintf(command, sizeof(command), "m%s", text);
            SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, strlen(command) + 1, command);
        }
    }
}

static void ui_event_buttonPrev(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        if (isFirstStart) {
            ChangePage(PAGE_SELFTEST_NETWORK);
        } else {
            ChangePage(PAGE_SETTINGS);
        }
    }
}

static void ui_event_buttonNext(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        if (isFirstStart) {
            ChangePage(PAGE_SELFTEST_DEVICE_BINDING);
        } else {
            ChangePage(PAGE_SETTINGS);
        }
    }
}

static void AskTimezone(lv_timer_t *timer)
{
    LV_UNUSED(timer);
    GetPrinterItem(UI_GET_DEVICE_CONFIG_STATE, 1, "m");
}

static void ui_event_Screen_TimezoneSettings(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_SCREEN_LOADED) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_TimezoneSettings.c:431", "load the TimezoneSettings.");
        if (isFirstLoad != 0) {
            lv_timer_t *timer = lv_timer_create(AskTimezone, 100, NULL);
            lv_timer_set_repeat_count(timer, 1);
            isFirstLoad = 0;
        }
        unsigned char language = GetLanguage();
        LV_UNUSED(language);
        if (isFirstStart) {
            lv_obj_clear_flag(timezoneSettingsButtonPrev, LV_OBJ_FLAG_HIDDEN);
            lv_obj_align(timezoneSettingsButtonPrev, LV_ALIGN_TOP_LEFT, 200, 400);
            lv_obj_align(timezoneSettingsButtonNext, LV_ALIGN_TOP_RIGHT, -200, 400);
            lv_label_set_text(timezoneSettingsLabelNext, textNext[GetLanguage()]);
        } else {
            lv_obj_add_flag(timezoneSettingsButtonPrev, LV_OBJ_FLAG_HIDDEN);
            lv_obj_align(timezoneSettingsButtonNext, LV_ALIGN_TOP_MID, 0, 400);
            lv_label_set_text(timezoneSettingsLabelNext, textOK_3[GetLanguage()]);
        }
    }
}

void TimezoneSettingsShow(const char *timezone)
{
    if (timezone != NULL) {
        unsigned char index = FindZone(timezone);
        if (index <= 36) {
            if (chosenRow != NULL) {
                lv_obj_clear_state(chosenRow->checkbox, LV_STATE_CHECKED);
                lv_obj_add_flag(chosenRow->image, LV_OBJ_FLAG_HIDDEN);
            }
            chosenRow = rows[index];
            lv_obj_add_state(chosenRow->checkbox, LV_STATE_CHECKED);
            lv_obj_clear_flag(chosenRow->image, LV_OBJ_FLAG_HIDDEN);
            logcImpl(1, "k1_horizontal_ui/ui_Screen_TimezoneSettings.c:478",
                     "timezone successful match, the content:%s", lv_checkbox_get_text(rows[index]->checkbox));
        } else {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_TimezoneSettings.c:481", "timezone match failed, the content:%s",
                     timezone);
        }
    }
}

void TimezoneSettingsShowLanguage(void)
{
    unsigned char language = GetLanguage();
    if (timezoneSettingsLabelTitle != NULL)
        lv_label_set_text(timezoneSettingsLabelTitle, textTimeZone_1[language]);
    if (timezoneSettingsLabelPrev != NULL)
        lv_label_set_text(timezoneSettingsLabelPrev, textPrev[language]);
    if (timezoneSettingsLabelNext != NULL)
        lv_label_set_text(timezoneSettingsLabelNext, textNext[language]);
    if (language != 0) {
        for (int i = 0; i <= 36; i++)
            lv_checkbox_set_text(rows[i]->checkbox, names[i]);
    } else {
        for (int i = 0; i <= 36; i++)
            lv_checkbox_set_text(rows[i]->checkbox, chineseNames[i]);
    }
}

static const char *ZoneAt(unsigned char index)
{
    if (index > 36)
        return NULL;
    return zones[index];
}

static unsigned char FindZone(const char *text)
{
    unsigned char index = 37;
    if (text == NULL)
        return index;
    for (int i = 0; i <= 36; i++) {
        if (strncmp(zones[i], text, strlen(text)) == 0) {
            index = i;
            break;
        }
    }
    return index;
}

const char *TimezoneName(const char *text)
{
    if (text == NULL)
        return NULL;
    unsigned char index = FindZone(text);
    if (index > 36)
        return NULL;
    const char *name = NULL;
    if (GetLanguage() != 0) {
        name = names[index];
    } else {
        name = chineseNames[index];
    }
    return name;
}
