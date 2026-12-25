/* The chamber light: by itself, off when the printer idles, or by hand.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_screen_smart_light_settings.c (0x1ccff0-0x1cf018), 1:1 reference. GPLv3. */
#include "ui_screen_smart_light_settings.h"

#include "language.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui.h"

lv_obj_t *ui_screen_smart_light_settings;
static void *unused1 __attribute__((unused));
static lv_obj_t *panelNavigation;
static lv_obj_t *imageHome;
static lv_obj_t *imageAxisMove;
static lv_obj_t *imageFiles;
static lv_obj_t *imageSettings;
static lv_obj_t *imageService;
static lv_obj_t *panelBody;
static lv_obj_t *panelContent;
static lv_obj_t *panelTitle;
static lv_obj_t *labelTitle;
static lv_obj_t *buttonBack;
static lv_obj_t *labelBack;
static lv_obj_t *choiceAutomatic;
static lv_obj_t *labelAutomatic;
static lv_obj_t *choiceManual;
static lv_obj_t *labelManual;

static lv_obj_t *SmartLightCreateChoice(lv_obj_t *parent, const char *text);
static void SmartLightCheckChoice(const lv_obj_t *choice, bool check);
static void SmartLightSetChoiceText(const lv_obj_t *choice, const char *text);

static void ui_event_buttonBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        ChangePage(PAGE_SETTINGS);
}

static void ui_event_screen_smart_light_settings(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_SCREEN_LOADED)
        logcImpl(1, "k1_horizontal_ui/ui_screen_smart_light_settings.c:60", "load camerasetting page.");
}

static void ui_event_navigation(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_CLICKED) {
        if (target == imageHome)
            ChangePage(PAGE_PRINT_HOME);
        if (target == imageAxisMove)
            ChangePage(PAGE_AXIS_MOVE);
        if (target == imageFiles)
            ChangePage(PAGE_FILE_MANAGE);
        if (target == imageSettings)
            ChangePage(PAGE_SETTINGS);
        if (target == imageService)
            ChangePage(PAGE_CUSTOMER_SERVICE);
    }
}

static void ui_event_choiceAutomatic(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        CmdSetSmartLight(1);
}

static void ui_event_choiceManual(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        CmdSetSmartLight(0);
}

void ui_screen_smart_light_settings_screen_init(void)
{
    ui_screen_smart_light_settings = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_screen_smart_light_settings, LV_OBJ_FLAG_SCROLLABLE);
    unsigned char language = GetLanguage();
    char text[40] __attribute__((unused)) = {0};
    panelNavigation = lv_obj_create(ui_screen_smart_light_settings);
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
    panelBody = lv_obj_create(ui_screen_smart_light_settings);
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
    lv_obj_set_x(panelContent, -1);
    lv_obj_set_y(panelContent, 0);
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
    labelTitle = lv_label_create(panelTitle);
    lv_obj_set_width(labelTitle, LV_SIZE_CONTENT);
    lv_obj_set_height(labelTitle, LV_SIZE_CONTENT);
    lv_obj_set_x(labelTitle, 15);
    lv_obj_set_y(labelTitle, 0);
    lv_obj_set_align(labelTitle, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelTitle, textChamberLight[language]);
    lv_obj_set_style_text_color(labelTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelTitle, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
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
    choiceAutomatic = SmartLightCreateChoice(panelContent, textAutomaticMode[language]);
    if (choiceAutomatic != NULL)
        lv_obj_set_y(choiceAutomatic, 104);
    labelAutomatic = lv_label_create(panelContent);
    lv_obj_set_width(labelAutomatic, 600);
    lv_obj_set_height(labelAutomatic, LV_SIZE_CONTENT);
    lv_obj_set_align(labelAutomatic, LV_ALIGN_TOP_LEFT);
    lv_obj_set_x(labelAutomatic, 75);
    lv_obj_set_y(labelAutomatic, 141);
    lv_label_set_text(labelAutomatic, textTheLightComesOffWhenIdling[language]);
    lv_obj_set_style_text_align(labelAutomatic, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelAutomatic, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelAutomatic, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelAutomatic, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    choiceManual = SmartLightCreateChoice(panelContent, textManualMode[language]);
    if (choiceManual != NULL)
        lv_obj_set_y(choiceManual, 209);
    labelManual = lv_label_create(panelContent);
    lv_obj_set_width(labelManual, 600);
    lv_obj_set_height(labelManual, LV_SIZE_CONTENT);
    lv_obj_set_align(labelManual, LV_ALIGN_TOP_LEFT);
    lv_obj_set_x(labelManual, 75);
    lv_obj_set_y(labelManual, 248);
    lv_label_set_text(labelManual, textTheLightNeedsToBeManually[language]);
    lv_obj_set_style_text_align(labelManual, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelManual, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelManual, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelManual, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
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
    lv_obj_add_event_cb(ui_screen_smart_light_settings, ui_event_screen_smart_light_settings, LV_EVENT_SCREEN_LOADED,
                        NULL);
    lv_obj_add_event_cb(buttonBack, ui_event_buttonBack, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(choiceAutomatic, ui_event_choiceAutomatic, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(choiceManual, ui_event_choiceManual, LV_EVENT_CLICKED, NULL);
    SmartLightShowSwitch(0);
}

void SmartLightShowLanguage(void)
{
    unsigned char language = GetLanguage();
    char text[40] __attribute__((unused)) = {0};
    if (labelTitle != NULL)
        lv_label_set_text(labelTitle, textChamberLight[language]);
    if (labelBack != NULL)
        lv_label_set_text(labelBack, textBack[language]);
    if (labelManual != NULL)
        lv_label_set_text(labelManual, textTheLightNeedsToBeManually[language]);
    if (labelAutomatic != NULL)
        lv_label_set_text(labelAutomatic, textTheLightComesOffWhenIdling[language]);
    if (choiceAutomatic != NULL)
        SmartLightSetChoiceText(choiceAutomatic, textAutomaticMode[language]);
    if (choiceManual != NULL)
        SmartLightSetChoiceText(choiceManual, textManualMode[language]);
}

void SmartLightShowSwitch(bool on)
{
    if (choiceAutomatic != NULL && choiceManual != NULL) {
        SmartLightCheckChoice(choiceAutomatic, on);
        SmartLightCheckChoice(choiceManual, !on & 1);
    } else if (choiceManual != NULL) {
        SmartLightCheckChoice(choiceManual, true);
    } else if (choiceAutomatic != NULL) {
        SmartLightCheckChoice(choiceAutomatic, true);
    }
}

static lv_obj_t *SmartLightCreateChoice(lv_obj_t *parent, const char *text)
{
    if (parent == NULL || text == NULL)
        return NULL;
    lv_obj_t *panel = lv_obj_create(parent);
    if (panel == NULL)
        return NULL;
    lv_obj_set_style_radius(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panel, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panel, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_height(panel, 40);
    lv_obj_set_width(panel, lv_pct(100));
    lv_obj_t *dot = lv_obj_create(panel);
    if (dot != NULL) {
        lv_obj_set_style_radius(dot, 20, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(dot, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(dot, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(dot, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_opa(dot, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(dot, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(dot, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_CHECKED);
        lv_obj_set_style_border_opa(dot, 255, LV_PART_MAIN | LV_STATE_CHECKED);
        lv_obj_set_style_border_width(dot, 2, LV_PART_MAIN | LV_STATE_CHECKED);
        lv_obj_set_style_pad_all(dot, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_img_src(dot, NULL, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_img_src(dot, &ui_img_shared_18x18, LV_PART_MAIN | LV_STATE_CHECKED);
        lv_obj_set_height(dot, 32);
        lv_obj_set_width(dot, 32);
        lv_obj_align(dot, LV_ALIGN_LEFT_MID, 32, 0);
        lv_obj_add_flag(dot, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_EVENT_BUBBLE);
    }
    lv_obj_t *label = lv_label_create(panel);
    if (label != NULL) {
        lv_obj_set_width(label, LV_SIZE_CONTENT);
        lv_obj_set_height(label, LV_SIZE_CONTENT);
        lv_obj_align(label, LV_ALIGN_LEFT_MID, 75, 0);
        lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(label, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(label, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
        lv_label_set_text(label, text);
        lv_obj_add_flag(dot, LV_OBJ_FLAG_EVENT_BUBBLE);
    }
    if (label == NULL || dot == NULL) {
        lv_obj_del(panel);
        panel = NULL;
    }
    return panel;
}

static void SmartLightCheckChoice(const lv_obj_t *choice, bool check)
{
    if (choice == NULL || lv_obj_get_child_cnt(choice) <= 1)
        return;
    lv_obj_t *child = lv_obj_get_child(choice, 0);
    if (child == NULL)
        return;
    if (check) {
        lv_obj_add_state(child, LV_STATE_CHECKED);
    } else {
        lv_obj_clear_state(child, LV_STATE_CHECKED);
    }
}

bool SmartLightIsChoiceChecked(const lv_obj_t *obj)
{
    if (obj == NULL || lv_obj_get_child_cnt(obj) <= 1)
        return false;
    lv_obj_t *child = lv_obj_get_child(obj, 0);
    if (child == NULL)
        return false;
    return lv_obj_has_state(child, LV_STATE_CHECKED);
}

static void SmartLightSetChoiceText(const lv_obj_t *choice, const char *text)
{
    if (choice == NULL || lv_obj_get_child_cnt(choice) <= 1 || text == NULL)
        return;
    lv_obj_t *child = lv_obj_get_child(choice, 1);
    if (child == NULL)
        return;
    lv_label_set_text(child, text);
}
