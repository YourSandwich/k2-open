/* k1_horizontal_ui/ui_custom_print_opt_screen.c of display-server 1.1.8.0 (0x127440-0x128098). GPLv3. */
#include "ui_custom_print_opt_screen.h"

#include "language.h"
#include "logc.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui_Screen_Widgets.h"

static lv_obj_t *printOptions;
static lv_obj_t *labelTitle;
static lv_obj_t *labelPause;
static lv_obj_t *labelStop;
static void *unused1 __attribute__((unused));
static lv_obj_t *buttonPause;
static lv_obj_t *buttonStop;
static void *unused2 __attribute__((unused));
static unsigned char isPrinting;
static void (*whenPaused)(void);
static void (*whenStopped)(void);

static void ClosePrintOptions(void)
{
    if (printOptions == NULL) {
        return;
    }
    lv_obj_add_flag(printOptions, LV_OBJ_FLAG_HIDDEN);
    if (lv_layer_top() != NULL) {
        lv_obj_clear_flag(lv_layer_top(), LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_opa(lv_layer_top(), 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    lv_obj_set_style_bg_color(printOptions, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(printOptions, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    logcImpl(1, "k1_horizontal_ui/ui_custom_print_opt_screen.c:38", "----- close_print_opt_screen");
    ShowSideBar();
}

bool IsPrintOptionsShown(void)
{
    if (printOptions == NULL) {
        return 0;
    }
    if (lv_obj_has_flag(printOptions, LV_OBJ_FLAG_HIDDEN)) {
        return 0;
    }
    return 1;
}

static void ui_event_buttonPause(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    switch (code) {
    case LV_EVENT_CLICKED:
        ClosePrintOptions();
        if (whenPaused != NULL) {
            whenPaused();
        }
        break;
    default:
        break;
    }
}

static void ui_event_buttonStop(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    switch (code) {
    case LV_EVENT_CLICKED:
        ClosePrintOptions();
        if (whenStopped != NULL) {
            whenStopped();
        }
        break;
    default:
        break;
    }
}

static void ui_event_printOptions(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    switch (code) {
    case LV_EVENT_CLICKED:
        ClosePrintOptions();
        break;
    default:
        break;
    }
}

void ShowPrintOptions(unsigned char printing, void (*pause)(void), void (*stop)(void))
{
    if (printOptions == NULL) {
        lv_obj_t *panel = lv_obj_create(lv_layer_top());
        printOptions = panel;
        if (lv_layer_top() != NULL) {
            lv_obj_add_flag(lv_layer_top(), LV_OBJ_FLAG_CLICKABLE);
        }
        lv_obj_set_width(panel, 800);
        lv_obj_set_height(panel, 480);
        lv_obj_set_align(panel, LV_ALIGN_CENTER);
        lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(panel, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(panel, 200, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_side(panel, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        labelTitle = lv_label_create(printOptions);
        lv_obj_set_width(labelTitle, LV_SIZE_CONTENT);
        lv_obj_set_height(labelTitle, LV_SIZE_CONTENT);
        lv_obj_align(labelTitle, LV_ALIGN_TOP_MID, 0, 103);
        lv_obj_set_style_text_color(labelTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(labelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(labelTitle, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(labelTitle, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        buttonPause = lv_btn_create(printOptions);
        lv_obj_set_width(buttonPause, 146);
        lv_obj_set_height(buttonPause, 60);
        lv_obj_align(buttonPause, LV_ALIGN_TOP_MID, 0, 171);
        lv_obj_add_flag(buttonPause, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(buttonPause, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(buttonPause, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(buttonPause, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(buttonPause, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(buttonPause, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(buttonPause, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_side(buttonPause, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_color(buttonPause, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_opa(buttonPause, 255, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_width(buttonPause, 2, LV_PART_MAIN | LV_STATE_PRESSED);
        labelPause = lv_label_create(buttonPause);
        lv_obj_set_width(labelPause, 110);
        lv_obj_set_height(labelPause, 35);
        lv_obj_set_align(labelPause, LV_ALIGN_CENTER);
        lv_label_set_long_mode(labelPause, LV_LABEL_LONG_SCROLL_CIRCULAR);
        lv_obj_set_style_text_font(labelPause, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_long_mode(labelPause, LV_LABEL_LONG_SCROLL_CIRCULAR);
        lv_obj_set_style_text_align(labelPause, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        buttonStop = lv_btn_create(printOptions);
        lv_obj_set_width(buttonStop, 146);
        lv_obj_set_height(buttonStop, 60);
        lv_obj_align(buttonStop, LV_ALIGN_TOP_MID, 0, 286);
        lv_obj_add_flag(buttonStop, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(buttonStop, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(buttonStop, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(buttonStop, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(buttonStop, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(buttonStop, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(buttonStop, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_side(buttonStop, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_color(buttonStop, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_opa(buttonStop, 255, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_width(buttonStop, 2, LV_PART_MAIN | LV_STATE_PRESSED);
        labelStop = lv_label_create(buttonStop);
        lv_obj_set_width(labelStop, 110);
        lv_obj_set_height(labelStop, 35);
        lv_obj_set_align(labelStop, LV_ALIGN_CENTER);
        lv_label_set_long_mode(labelStop, LV_LABEL_LONG_SCROLL_CIRCULAR);
        lv_obj_set_style_text_font(labelStop, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_long_mode(labelStop, LV_LABEL_LONG_SCROLL_CIRCULAR);
        lv_obj_set_style_text_align(labelStop, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_add_event_cb(buttonPause, ui_event_buttonPause, LV_EVENT_ALL, NULL);
        lv_obj_add_event_cb(buttonStop, ui_event_buttonStop, LV_EVENT_ALL, NULL);
        lv_obj_add_event_cb(printOptions, ui_event_printOptions, LV_EVENT_ALL, NULL);
    } else if (lv_layer_top() != NULL) {
        lv_obj_add_flag(lv_layer_top(), LV_OBJ_FLAG_CLICKABLE);
    }
    unsigned char language = GetLanguage();
    if (printing != 0) {
        lv_label_set_text(labelPause, textPause[language]);
    } else {
        lv_label_set_text(labelPause, textProceed[language]);
    }
    lv_label_set_text(labelStop, textStop[language]);
    lv_label_set_text(labelTitle, textPleaseChooseAnOption[language]);
    isPrinting = printing;
    whenStopped = stop;
    whenPaused = pause;
    if (lv_layer_top() != NULL) {
        lv_obj_set_style_bg_color(lv_layer_top(), lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(lv_layer_top(), 204, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    lv_obj_set_style_bg_color(printOptions, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(printOptions, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(printOptions, LV_OBJ_FLAG_HIDDEN);
    HideSideBar();
}
