/* k1_horizontal_ui/ui_custom_reminderbox.c of display-server 1.1.8.0 (0x128098-0x128a3c). GPLv3. */
#include "ui_custom_reminderbox.h"

#include "logc.h"
#include "mystyle.h"
#include "ui_Screen_OFF.h"
#include "ui_Screen_Widgets.h"

static lv_obj_t *reminderBox;
static lv_obj_t *panelBox;
static lv_obj_t *labelText;
static lv_obj_t *imageIcon;
static void (*whenDone)(void);

static void CloseReminderBox(void);

static void ui_event_panelBox(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    switch (code) {
    case LV_EVENT_CLICKED:
        if (!lv_obj_has_flag(reminderBox, LV_OBJ_FLAG_HIDDEN)) {
            CloseReminderBox();
        }
        break;
    default:
        break;
    }
}

static void ReminderBoxExpired(lv_timer_t *timer)
{
    (void)timer;
    if (lv_obj_has_flag(reminderBox, LV_OBJ_FLAG_HIDDEN)) {
        return;
    }
    if (whenDone != NULL) {
        whenDone();
    }
    CloseReminderBox();
}

void ShowReminderBox(const char *text, bool icon)
{
    if (lv_layer_top() == NULL) {
        return;
    }
    if (IsScreenOff()) {
        CloseScreenOff();
    }
    if (reminderBox == NULL) {
        lv_obj_t *panel = lv_obj_create(lv_layer_top());
        if (panel == NULL) {
            return;
        }
        reminderBox = panel;
        lv_obj_set_width(panel, 800);
        lv_obj_set_height(panel, 480);
        lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(panel, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(panel, 204, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_side(panel, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        panelBox = lv_obj_create(panel);
        lv_obj_set_width(panelBox, 480);
        lv_obj_set_height(panelBox, 50);
        lv_obj_set_align(panelBox, LV_ALIGN_CENTER);
        lv_obj_clear_flag(panelBox, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(panelBox, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(panelBox, lv_color_hex(0x36383C), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(panelBox, 180, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(panelBox, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(panelBox, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_side(panelBox, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
        imageIcon = lv_img_create(panelBox);
        lv_obj_set_width(imageIcon, 30);
        lv_obj_set_height(imageIcon, 30);
        lv_obj_set_x(imageIcon, -12);
        lv_obj_set_y(imageIcon, -12);
        lv_obj_add_flag(imageIcon, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_ADV_HITTEST);
        lv_obj_clear_flag(imageIcon, LV_OBJ_FLAG_SCROLLABLE);
        labelText = lv_label_create(panelBox);
        lv_obj_set_width(labelText, 430);
        lv_obj_set_height(labelText, LV_SIZE_CONTENT);
        lv_obj_set_x(labelText, 21);
        lv_obj_set_y(labelText, 0);
        lv_obj_set_align(labelText, LV_ALIGN_CENTER);
        lv_label_set_long_mode(labelText, LV_LABEL_LONG_WRAP);
        lv_obj_set_style_text_font(labelText, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_recolor(labelText, 1);
        lv_obj_add_event_cb(panelBox, ui_event_panelBox, LV_EVENT_ALL, NULL);
    } else {
        lv_obj_clear_flag(reminderBox, LV_OBJ_FLAG_HIDDEN);
    }
    if (icon) {
        if (imageIcon != NULL) {
            lv_obj_clear_flag(imageIcon, LV_OBJ_FLAG_HIDDEN);
        }
        if (labelText != NULL) {
            lv_obj_set_x(labelText, 21);
            lv_obj_set_width(labelText, 430);
            lv_obj_set_style_text_align(labelText, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
        }
    } else {
        if (imageIcon != NULL) {
            lv_obj_add_flag(imageIcon, LV_OBJ_FLAG_HIDDEN);
        }
        if (labelText != NULL) {
            lv_obj_set_x(labelText, 0);
            lv_obj_set_width(labelText, 470);
            lv_obj_set_style_text_align(labelText, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        }
    }
    if (labelText != NULL) {
        if (text != NULL) {
            lv_label_set_text(labelText, text);
        } else {
            lv_label_set_text(labelText, "");
        }
        lv_obj_update_layout(labelText);
        lv_coord_t height = lv_obj_get_height(labelText);
        if (height > 50) {
            lv_obj_set_height(panelBox, height + 10);
        } else {
            lv_obj_set_height(panelBox, 50);
        }
    }
    whenDone = NULL;
    if (panelBox != NULL) {
        lv_obj_clear_flag(panelBox, LV_OBJ_FLAG_CLICKABLE);
    }
    HideSideBar();
}

void ReminderBoxSetIcon(const void *image)
{
    if (image != NULL && imageIcon != NULL) {
        lv_obj_set_style_bg_img_src(imageIcon, image, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
}

static void CloseReminderBox(void)
{
    if (reminderBox != NULL) {
        lv_obj_add_flag(reminderBox, LV_OBJ_FLAG_HIDDEN);
    }
    logcImpl(1, "k1_horizontal_ui/ui_custom_reminderbox.c:172", "----- close_custom_reminderbox");
    ShowSideBar();
}

void ReminderBoxSetClosable(bool on)
{
    if (on) {
        if (panelBox != NULL) {
            lv_obj_add_flag(panelBox, LV_OBJ_FLAG_CLICKABLE);
        }
    } else if (panelBox != NULL) {
        lv_obj_clear_flag(panelBox, LV_OBJ_FLAG_CLICKABLE);
    }
}

void ReminderBoxCloseAfter(unsigned short seconds, void (*done)(void))
{
    whenDone = done;
    lv_timer_t *timer = lv_timer_create(ReminderBoxExpired, seconds * 1000, NULL);
    lv_timer_set_repeat_count(timer, 1);
}
