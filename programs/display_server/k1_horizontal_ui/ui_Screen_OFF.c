/* The dark page while the screen sleeps: a black area above every page, which a touch takes away.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_OFF.c (0xcdaa8-0xcdf60), 1:1 reference. GPLv3. */
#include "ui_Screen_OFF.h"

#include "commu_thread.h"
#include "logc.h"

lv_obj_t *ui_Screen_OFF;
lv_obj_t *ui_Screen_OFFCover;

static void ui_event_Screen_OFF(lv_event_t *e);

void ui_Screen_OFF_screen_init(void)
{
    ui_Screen_OFF = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_Screen_OFF, LV_OBJ_FLAG_SCROLLABLE);

    ui_Screen_OFFCover = lv_obj_create(lv_layer_sys());
    lv_obj_set_width(ui_Screen_OFFCover, 800);
    lv_obj_set_height(ui_Screen_OFFCover, 480);
    lv_obj_clear_flag(ui_Screen_OFFCover, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(ui_Screen_OFFCover, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(ui_Screen_OFFCover, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_Screen_OFFCover, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(ui_Screen_OFFCover, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(ui_Screen_OFFCover, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ui_Screen_OFFCover, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(ui_Screen_OFFCover, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(ui_Screen_OFFCover, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(ui_Screen_OFFCover, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(ui_Screen_OFFCover, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(ui_Screen_OFFCover, LV_OBJ_FLAG_HIDDEN);

    lv_obj_add_event_cb(ui_Screen_OFFCover, ui_event_Screen_OFF, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_Screen_OFF, ui_event_Screen_OFF, LV_EVENT_ALL, NULL);
}

static void ui_event_Screen_OFF(lv_event_t *e)
{
    lv_event_code_t event_code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (event_code == LV_EVENT_SCREEN_LOADED) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_OFF.c:46", "load screen_off page");
        lv_obj_move_to_index(ui_Screen_OFFCover, -1);
    }
    if (event_code == LV_EVENT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_OFF.c:50", "quit screen_off page.");
        CloseScreenOff();
    }
}

void ShowScreenOff(void)
{
    lv_obj_clear_flag(ui_Screen_OFFCover, LV_OBJ_FLAG_HIDDEN);
}

void CloseScreenOff(void)
{
    SetPrinterItem(27, 1, "2");
    if (ui_Screen_OFFCover)
        lv_obj_add_flag(ui_Screen_OFFCover, LV_OBJ_FLAG_HIDDEN);

    for (int i = 0; i < 3; i++) {
        if (!ui_Screen_OFFCover)
            break;
        if (lv_obj_is_visible(ui_Screen_OFFCover)) {
            lv_obj_add_flag(ui_Screen_OFFCover, LV_OBJ_FLAG_HIDDEN);
            logcImpl(1, "k1_horizontal_ui/ui_Screen_OFF.c:76", "-------close screen off retry time : %d!", i);
        } else {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_OFF.c:80", "-------close screen off success!");
            break;
        }
    }
}

bool IsScreenOff(void)
{
    if (!ui_Screen_OFFCover)
        return false;
    return !lv_obj_has_flag(ui_Screen_OFFCover, LV_OBJ_FLAG_HIDDEN);
}
