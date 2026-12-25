/* Wearing parts of the printer: tube, nozzle wiper, air filter, cutter and nozzle, each with a dot when it is due and a tip with a link to Creality's wiki.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_screen_consumable_parts_replacement.c (0x1923d4-0x1957a8), 1:1 reference. GPLv3. */
#include "ui_screen_consumable_parts_replacement.h"

#include "custom.h"
#include "language.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_Screen_CustomerService.h"
#include "ui_Screen_Widgets.h"

lv_obj_t *ui_screen_consumable_parts_replacement;
static lv_obj_t *panelNavigation;
static lv_obj_t *panelBody;
static lv_obj_t *panelContent;
static lv_obj_t *panelTitle;
static lv_obj_t *labelTitle;
static lv_obj_t *buttonBack;
static lv_obj_t *labelBack;
static lv_obj_t *rowTube;
static lv_obj_t *dotTube;
static lv_obj_t *labelTube;
static lv_obj_t *imageTubeMore;
static lv_obj_t *rowWiper;
static lv_obj_t *dotWiper;
static lv_obj_t *labelWiper;
static lv_obj_t *imageWiperMore;
static lv_obj_t *rowFilter;
static lv_obj_t *dotFilter;
static lv_obj_t *labelFilter;
static lv_obj_t *imageFilterMore;
static lv_obj_t *rowCutter;
static lv_obj_t *dotCutter;
static lv_obj_t *labelCutter;
static lv_obj_t *imageCutterMore;
static lv_obj_t *rowNozzle;
static lv_obj_t *dotNozzle;
static lv_obj_t *labelNozzle;
static lv_obj_t *imageNozzleMore;

static void ui_event_rowTube(lv_event_t *e);
static void ui_event_rowWiper(lv_event_t *e);
static void ui_event_rowFilter(lv_event_t *e);
static void ui_event_rowCutter(lv_event_t *e);
static void ui_event_rowNozzle(lv_event_t *e);

static void ui_event_buttonBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        ChangePage(PAGE_CUSTOMER_SERVICE);
}

static void ui_event_screen_consumable_parts_replacement(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_SCREEN_LOADED)
        logcImpl(1, "k1_horizontal_ui/ui_screen_consumable_parts_replacement.c:110", "load camerasetting page.");
}

void ui_screen_consumable_parts_replacement_screen_init(void)
{
    ui_screen_consumable_parts_replacement = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_screen_consumable_parts_replacement, LV_OBJ_FLAG_SCROLLABLE);
    unsigned char language = GetLanguage();
    char text[40] __attribute__((unused)) = {0};
    panelNavigation = lv_obj_create(ui_screen_consumable_parts_replacement);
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
    panelBody = lv_obj_create(ui_screen_consumable_parts_replacement);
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
    lv_label_set_text(labelTitle, textPrinterConsumableReplacement[language]);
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
    short top = 70;
    short line = 0;
    short step = 61;
    rowTube = lv_obj_create(panelContent);
    lv_obj_set_width(rowTube, 696);
    lv_obj_set_height(rowTube, 61);
    lv_obj_set_x(rowTube, 0);
    lv_obj_set_y(rowTube, top + step * line++);
    lv_obj_clear_flag(rowTube, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(rowTube, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rowTube, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(rowTube, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(rowTube, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelTube = lv_label_create(rowTube);
    lv_obj_set_width(labelTube, LV_SIZE_CONTENT);
    lv_obj_set_height(labelTube, LV_SIZE_CONTENT);
    lv_obj_set_x(labelTube, 26);
    lv_obj_set_y(labelTube, 0);
    lv_obj_set_align(labelTube, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelTube, textPTFETube[language]);
    lv_obj_set_style_text_color(labelTube, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelTube, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelTube, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    dotTube = lv_obj_create(rowTube);
    lv_obj_set_width(dotTube, 6);
    lv_obj_set_height(dotTube, 6);
    lv_obj_align_to(dotTube, labelTube, LV_ALIGN_OUT_RIGHT_TOP, 5, 3);
    lv_obj_set_style_radius(dotTube, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(dotTube, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(dotTube, lv_color_hex(0xFF4848), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(dotTube, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(dotTube, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(dotTube, LV_OBJ_FLAG_HIDDEN);
    imageTubeMore = lv_img_create(rowTube);
    lv_img_set_src(imageTubeMore, &ui_img_shared_14x28);
    lv_obj_set_width(imageTubeMore, 14);
    lv_obj_set_height(imageTubeMore, 28);
    lv_obj_set_x(imageTubeMore, -36);
    lv_obj_set_align(imageTubeMore, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(imageTubeMore, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageTubeMore, LV_OBJ_FLAG_SCROLLABLE);
    rowWiper = lv_obj_create(panelContent);
    lv_obj_set_width(rowWiper, 696);
    lv_obj_set_height(rowWiper, 61);
    lv_obj_set_x(rowWiper, 0);
    lv_obj_set_y(rowWiper, top + step * line++);
    lv_obj_clear_flag(rowWiper, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(rowWiper, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rowWiper, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(rowWiper, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(rowWiper, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelWiper = lv_label_create(rowWiper);
    lv_obj_set_width(labelWiper, LV_SIZE_CONTENT);
    lv_obj_set_height(labelWiper, LV_SIZE_CONTENT);
    lv_obj_set_x(labelWiper, 26);
    lv_obj_set_y(labelWiper, 0);
    lv_obj_set_align(labelWiper, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelWiper, textNozzleWiper[language]);
    lv_obj_set_style_text_color(labelWiper, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelWiper, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelWiper, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    dotWiper = lv_obj_create(rowWiper);
    lv_obj_set_width(dotWiper, 6);
    lv_obj_set_height(dotWiper, 6);
    lv_obj_align_to(dotWiper, labelWiper, LV_ALIGN_OUT_RIGHT_TOP, 5, 3);
    lv_obj_set_style_radius(dotWiper, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(dotWiper, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(dotWiper, lv_color_hex(0xFF4848), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(dotWiper, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(dotWiper, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(dotWiper, LV_OBJ_FLAG_HIDDEN);
    imageWiperMore = lv_img_create(rowWiper);
    lv_img_set_src(imageWiperMore, &ui_img_shared_14x28);
    lv_obj_set_width(imageWiperMore, 14);
    lv_obj_set_height(imageWiperMore, 28);
    lv_obj_set_x(imageWiperMore, -36);
    lv_obj_set_y(imageWiperMore, 0);
    lv_obj_set_align(imageWiperMore, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(imageWiperMore, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageWiperMore, LV_OBJ_FLAG_SCROLLABLE);
    rowFilter = lv_obj_create(panelContent);
    lv_obj_set_width(rowFilter, 696);
    lv_obj_set_height(rowFilter, 61);
    lv_obj_set_x(rowFilter, 0);
    lv_obj_set_y(rowFilter, top + step * line++);
    lv_obj_clear_flag(rowFilter, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(rowFilter, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rowFilter, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(rowFilter, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(rowFilter, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelFilter = lv_label_create(rowFilter);
    lv_obj_set_width(labelFilter, LV_SIZE_CONTENT);
    lv_obj_set_height(labelFilter, LV_SIZE_CONTENT);
    lv_obj_set_x(labelFilter, 26);
    lv_obj_set_y(labelFilter, 0);
    lv_obj_set_align(labelFilter, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelFilter, textAirFilter[language]);
    lv_obj_set_style_text_color(labelFilter, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelFilter, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelFilter, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    dotFilter = lv_obj_create(rowFilter);
    lv_obj_set_width(dotFilter, 6);
    lv_obj_set_height(dotFilter, 6);
    lv_obj_align_to(dotFilter, labelFilter, LV_ALIGN_OUT_RIGHT_TOP, 5, 3);
    lv_obj_set_style_radius(dotFilter, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(dotFilter, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(dotFilter, lv_color_hex(0xFF4848), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(dotFilter, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(dotFilter, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(dotFilter, LV_OBJ_FLAG_HIDDEN);
    imageFilterMore = lv_img_create(rowFilter);
    lv_img_set_src(imageFilterMore, &ui_img_shared_14x28);
    lv_obj_set_width(imageFilterMore, 14);
    lv_obj_set_height(imageFilterMore, 28);
    lv_obj_set_x(imageFilterMore, -36);
    lv_obj_set_y(imageFilterMore, 0);
    lv_obj_set_align(imageFilterMore, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(imageFilterMore, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageFilterMore, LV_OBJ_FLAG_SCROLLABLE);
    if (deviceModel == 1017) {
        lv_obj_add_flag(rowFilter, LV_OBJ_FLAG_HIDDEN);
        line--;
    }
    rowCutter = lv_obj_create(panelContent);
    lv_obj_set_width(rowCutter, 696);
    lv_obj_set_height(rowCutter, 61);
    lv_obj_set_x(rowCutter, 0);
    lv_obj_set_y(rowCutter, top + step * line++);
    lv_obj_clear_flag(rowCutter, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(rowCutter, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rowCutter, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(rowCutter, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(rowCutter, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelCutter = lv_label_create(rowCutter);
    lv_obj_set_width(labelCutter, LV_SIZE_CONTENT);
    lv_obj_set_height(labelCutter, LV_SIZE_CONTENT);
    lv_obj_set_x(labelCutter, 26);
    lv_obj_set_y(labelCutter, 0);
    lv_obj_set_align(labelCutter, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelCutter, textCutter[language]);
    lv_obj_set_style_text_color(labelCutter, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelCutter, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelCutter, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    dotCutter = lv_obj_create(rowCutter);
    lv_obj_set_width(dotCutter, 6);
    lv_obj_set_height(dotCutter, 6);
    lv_obj_align_to(dotCutter, labelCutter, LV_ALIGN_OUT_RIGHT_TOP, 5, 3);
    lv_obj_set_style_radius(dotCutter, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(dotCutter, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(dotCutter, lv_color_hex(0xFF4848), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(dotCutter, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(dotCutter, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(dotCutter, LV_OBJ_FLAG_HIDDEN);
    imageCutterMore = lv_img_create(rowCutter);
    lv_img_set_src(imageCutterMore, &ui_img_shared_14x28);
    lv_obj_set_width(imageCutterMore, 14);
    lv_obj_set_height(imageCutterMore, 28);
    lv_obj_set_x(imageCutterMore, -36);
    lv_obj_set_y(imageCutterMore, 0);
    lv_obj_set_align(imageCutterMore, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(imageCutterMore, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageCutterMore, LV_OBJ_FLAG_SCROLLABLE);
    rowNozzle = lv_obj_create(panelContent);
    lv_obj_set_width(rowNozzle, 696);
    lv_obj_set_height(rowNozzle, 61);
    lv_obj_set_x(rowNozzle, 0);
    lv_obj_set_y(rowNozzle, top + step * line++);
    lv_obj_clear_flag(rowNozzle, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(rowNozzle, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rowNozzle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(rowNozzle, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(rowNozzle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelNozzle = lv_label_create(rowNozzle);
    lv_obj_set_width(labelNozzle, LV_SIZE_CONTENT);
    lv_obj_set_height(labelNozzle, LV_SIZE_CONTENT);
    lv_obj_set_x(labelNozzle, 26);
    lv_obj_set_y(labelNozzle, 0);
    lv_obj_set_align(labelNozzle, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelNozzle, textNozzle[language]);
    lv_obj_set_style_text_color(labelNozzle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNozzle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNozzle, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    dotNozzle = lv_obj_create(rowNozzle);
    lv_obj_set_width(dotNozzle, 6);
    lv_obj_set_height(dotNozzle, 6);
    lv_obj_align_to(dotNozzle, labelNozzle, LV_ALIGN_OUT_RIGHT_TOP, 5, 3);
    lv_obj_set_style_radius(dotNozzle, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(dotNozzle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(dotNozzle, lv_color_hex(0xFF4848), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(dotNozzle, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(dotNozzle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(dotNozzle, LV_OBJ_FLAG_HIDDEN);
    imageNozzleMore = lv_img_create(rowNozzle);
    lv_img_set_src(imageNozzleMore, &ui_img_shared_14x28);
    lv_obj_set_width(imageNozzleMore, 14);
    lv_obj_set_height(imageNozzleMore, 28);
    lv_obj_set_x(imageNozzleMore, -36);
    lv_obj_set_y(imageNozzleMore, 0);
    lv_obj_set_align(imageNozzleMore, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(imageNozzleMore, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageNozzleMore, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(buttonBack, ui_event_buttonBack, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_screen_consumable_parts_replacement, ui_event_screen_consumable_parts_replacement,
                        LV_EVENT_SCREEN_LOADED, NULL);
    lv_obj_add_event_cb(rowTube, ui_event_rowTube, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(rowWiper, ui_event_rowWiper, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(rowFilter, ui_event_rowFilter, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(rowCutter, ui_event_rowCutter, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(rowNozzle, ui_event_rowNozzle, LV_EVENT_ALL, NULL);
}

void PartsShowLanguage(void)
{
    unsigned char language = GetLanguage();
    char text[40] __attribute__((unused)) = {0};
    if (labelTitle != NULL)
        lv_label_set_text(labelTitle, textPrinterConsumableReplacement[language]);
    if (labelBack != NULL)
        lv_label_set_text(labelBack, textBack[language]);
    if (labelTube != NULL) {
        lv_label_set_text(labelTube, textPTFETube[language]);
        if (dotTube != NULL)
            lv_obj_align_to(dotTube, labelTube, LV_ALIGN_OUT_RIGHT_TOP, 5, 3);
    }
    if (labelWiper != NULL) {
        lv_label_set_text(labelWiper, textNozzleWiper[language]);
        if (dotWiper != NULL)
            lv_obj_align_to(dotWiper, labelWiper, LV_ALIGN_OUT_RIGHT_TOP, 5, 3);
    }
    if (labelFilter != NULL) {
        lv_label_set_text(labelFilter, textAirFilter[language]);
        if (dotFilter != NULL)
            lv_obj_align_to(dotFilter, labelFilter, LV_ALIGN_OUT_RIGHT_TOP, 5, 3);
    }
    if (labelCutter != NULL) {
        lv_label_set_text(labelCutter, textCutter[language]);
        if (dotCutter != NULL)
            lv_obj_align_to(dotCutter, labelCutter, LV_ALIGN_OUT_RIGHT_TOP, 5, 3);
    }
    if (labelNozzle != NULL) {
        lv_label_set_text(labelNozzle, textNozzle[language]);
        if (dotNozzle != NULL)
            lv_obj_align_to(dotNozzle, labelNozzle, LV_ALIGN_OUT_RIGHT_TOP, 5, 3);
    }
}

static void TubeReplacedEvent(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        CloseMaintenanceTip();
        ShowSideBar();
        if (!IsPrintIdle()) {
            ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        CmdClearMaintenance("machine_wear_parts_replacement", "machine_teflon_tube");
    }
}

static void TubeTipCloseEvent(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        CloseMaintenanceTip();
        ShowSideBar();
    }
}

static void ui_event_rowTube(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        char *address = "https://wiki.creality.com/zh/k2-flagship-series/k2-plus/replace-ptfe-tube";
        if (deviceModel == 1017) {
            address = "https://wiki.creality.com/zh/sermoon-series/sermoon-m300/replace-ptfe-tube";
        } else if (deviceModel == 1015) {
            address = "https://wiki.creality.com/zh/k2-flagship-series/k2/replace-ptfe-tube";
        } else if (deviceModel == 1014) {
            address = "https://wiki.creality.com/zh/k2-flagship-series/k2-pro/replace-ptfe-tube";
        }
        ShowMaintenanceTip(textPTFETube[GetLanguage()], address, TubeReplacedEvent, TubeTipCloseEvent);
    }
}

static void WiperReplacedEvent(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        CloseMaintenanceTip();
        ShowSideBar();
        if (!IsPrintIdle()) {
            ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        CmdClearMaintenance("machine_wear_parts_replacement", "wipe_mouth_strip");
    }
}

static void WiperTipCloseEvent(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        CloseMaintenanceTip();
        ShowSideBar();
    }
}

static void ui_event_rowWiper(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        char *address = "https://wiki.creality.com/zh/k2-flagship-series/k2-plus/nozzle-wiper";
        if (deviceModel == 1017) {
            address = "https://wiki.creality.com/zh/sermoon-series/sermoon-m300/replace-wiper-adhesive-tape";
        } else if (deviceModel == 1015) {
            address = "https://wiki.creality.com/zh/k2-flagship-series/k2/nozzle-wiper";
        } else if (deviceModel == 1014) {
            address = "https://wiki.creality.com/zh/k2-flagship-series/k2-pro/nozzle-wiper";
        }
        ShowMaintenanceTip(textNozzleWiper[GetLanguage()], address, WiperReplacedEvent, WiperTipCloseEvent);
    }
}

static void FilterReplacedEvent(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        CloseMaintenanceTip();
        ShowSideBar();
        if (!IsPrintIdle()) {
            ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        CmdClearMaintenance("machine_wear_parts_replacement", "air_filter");
    }
}

static void FilterTipCloseEvent(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        CloseMaintenanceTip();
        ShowSideBar();
    }
}

static void ui_event_rowFilter(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        char *address = "https://wiki.creality.com/zh/k2-flagship-series/k2-plus/maintenance-tips";
        if (deviceModel == 1017) {
            address = "https://wiki.creality.com/zh/sermoon-series/sermoon-m300/replace-air-filter";
        } else if (deviceModel == 1015) {
            address = "https://wiki.creality.com/zh/k2-flagship-series/k2/maintenance-tips";
        } else if (deviceModel == 1014) {
            address = "https://wiki.creality.com/zh/k2-flagship-series/k2-pro/maintenance-tips";
        }
        ShowMaintenanceTip(textAirFilter[GetLanguage()], address, FilterReplacedEvent, FilterTipCloseEvent);
    }
}

static void CutterReplacedEvent(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        CloseMaintenanceTip();
        ShowSideBar();
        if (!IsPrintIdle()) {
            ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        CmdClearMaintenance("machine_wear_parts_replacement", "cut");
    }
}

static void CutterTipCloseEvent(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        CloseMaintenanceTip();
        ShowSideBar();
    }
}

static void ui_event_rowCutter(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        char *address = "https://wiki.creality.com/zh/k2-flagship-series/k2-plus/replace-cutter";
        if (deviceModel == 1017) {
            address = "https://wiki.creality.com/zh/sermoon-series/sermoon-m300/replace-cutter";
        } else if (deviceModel == 1015) {
            address = "https://wiki.creality.com/zh/k2-flagship-series/k2/replace-cutter";
        } else if (deviceModel == 1014) {
            address = "https://wiki.creality.com/zh/k2-flagship-series/k2-pro/replace-cutter";
        }
        ShowMaintenanceTip(textCutter[GetLanguage()], address, CutterReplacedEvent, CutterTipCloseEvent);
    }
}

static void NozzleReplacedEvent(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        CloseMaintenanceTip();
        ShowSideBar();
        if (!IsPrintIdle()) {
            ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        CmdClearMaintenance("machine_wear_parts_replacement", "nozzle");
    }
}

static void NozzleTipCloseEvent(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        CloseMaintenanceTip();
        ShowSideBar();
    }
}

static void ui_event_rowNozzle(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        char *address = "https://wiki.creality.com/zh/k2-flagship-series/k2-plus/replace-nozzle";
        if (deviceModel == 1017) {
            address = "https://wiki.creality.com/zh/sermoon-series/sermoon-m300/replace-nozzle";
        } else if (deviceModel == 1015) {
            address = "https://wiki.creality.com/zh/k2-flagship-series/k2/replace-nozzle";
        } else if (deviceModel == 1014) {
            address = "https://wiki.creality.com/zh/k2-flagship-series/k2-pro/replace-nozzle";
        }
        ShowMaintenanceTip(textNozzle[GetLanguage()], address, NozzleReplacedEvent, NozzleTipCloseEvent);
    }
}

void PartsShowTubeDue(bool due)
{
    if (dotTube == NULL)
        return;
    if (due) {
        lv_obj_clear_flag(dotTube, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(dotTube, LV_OBJ_FLAG_HIDDEN);
    }
}

void PartsShowNozzleWiperDue(bool due)
{
    if (dotWiper == NULL)
        return;
    if (due) {
        lv_obj_clear_flag(dotWiper, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(dotWiper, LV_OBJ_FLAG_HIDDEN);
    }
}

void PartsShowAirFilterDue(bool due)
{
    if (dotFilter == NULL)
        return;
    if (due) {
        lv_obj_clear_flag(dotFilter, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(dotFilter, LV_OBJ_FLAG_HIDDEN);
    }
}

void PartsShowCutterDue(bool due)
{
    if (dotCutter == NULL)
        return;
    if (due) {
        lv_obj_clear_flag(dotCutter, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(dotCutter, LV_OBJ_FLAG_HIDDEN);
    }
}

void PartsShowNozzleDue(bool due)
{
    if (dotNozzle == NULL)
        return;
    if (due) {
        lv_obj_clear_flag(dotNozzle, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(dotNozzle, LV_OBJ_FLAG_HIDDEN);
    }
}
