/* The pop-up with a title, a text and up to three buttons; no page opens this one.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_custom_messagebox.c (0x122bc0-0x1243b8), 1:1 reference. GPLv3. */
#include "ui_custom_messagebox.h"

#include "logc.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui_Screen_OFF.h"
#include "ui_Screen_Widgets.h"

static bool mayClose = true;
static lv_obj_t *cover;
static lv_obj_t *box;
static void *unused1[2] __attribute__((unused));
static lv_obj_t *buttons[3];
static lv_obj_t *names[3];
static lv_obj_t *titleLabel;
static lv_obj_t *textLabel;
static lv_obj_t *closeButton;
static void (*actions[3])(void);
static lv_color_t buttonColor;
static lv_color_t nameColor;

static void PressClose(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    switch (code) {
    case LV_EVENT_CLICKED:
        CloseMessagebox();
        break;
    default:
        break;
    }
}

static void PressButton1(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    switch (code) {
    case LV_EVENT_CLICKED:
        if (actions[0] != NULL) {
            actions[0]();
        }
        CloseMessagebox();
        break;
    default:
        break;
    }
}

static void PressButton2(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    switch (code) {
    case LV_EVENT_CLICKED:
        if (actions[1] != NULL) {
            actions[1]();
        }
        CloseMessagebox();
        break;
    default:
        break;
    }
}

static void PressButton3(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    switch (code) {
    case LV_EVENT_CLICKED:
        if (actions[2] != NULL) {
            actions[2]();
        }
        CloseMessagebox();
        break;
    default:
        break;
    }
}

/* in a row at the bottom, or one above the other below the text */
static void PlaceButtons(char inRow, int count, char hasText)
{
    if (count > 3) {
        count = 3;
    }
    if (count < 0) {
        count = 0;
    }
    int gap = 0;
    int x;
    int y;
    if (inRow) {
        gap = (390 - count * 130) / (count + 1);
        if (gap < 0) {
            gap = 0;
        }
        x = gap - 22;
        if (count == 1) {
            y = 178;
        } else {
            y = 206;
        }
    } else {
        if (hasText) {
            gap = (150 - count * 50) / (count + 1);
            y = gap + 128;
        } else {
            gap = (230 - count * 50) / (count + 1);
            y = gap + 48;
        }
        x = 108;
    }
    for (int i = 0; i < 3; i++) {
        if (buttons[i] == NULL) {
            continue;
        }
        if (i < count) {
            lv_obj_clear_flag(buttons[i], LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(buttons[i], LV_OBJ_FLAG_CLICKABLE);
            if (inRow) {
                lv_obj_set_y(buttons[i], y);
                lv_obj_set_x(buttons[i], i * (gap + 130) + x);
            } else {
                lv_obj_set_y(buttons[i], i * (gap + 50) + y);
                lv_obj_set_x(buttons[i], x);
            }
        } else {
            lv_obj_add_flag(buttons[i], LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(buttons[i], LV_OBJ_FLAG_CLICKABLE);
        }
        lv_obj_set_style_bg_color(buttons[i], buttonColor, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(buttons[i], nameColor, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (count == 2 && inRow && buttons[0] != NULL && buttons[1] != NULL) {
        lv_obj_set_x(buttons[0], 8);
        lv_obj_set_x(buttons[1], 208);
    }
}

void CloseMessagebox(void)
{
    if (cover == NULL) {
        return;
    }
    if (!mayClose) {
        return;
    }
    if (cover != NULL) {
        lv_obj_add_flag(cover, LV_OBJ_FLAG_HIDDEN);
    }
    if (box != NULL) {
        lv_obj_set_style_bg_color(box, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(box, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (lv_layer_top() != NULL) {
        lv_obj_clear_flag(lv_layer_top(), LV_OBJ_FLAG_CLICKABLE);
    }
    logcImpl(1, "k1_horizontal_ui/ui_custom_messagebox.c:226", "----- messagebox_close");
    ShowSideBar();
}

void ShowMessagebox(const char *title, const char *text, const char **buttonNames, void (**buttonActions)(void), int count,
                    char inRow, char withClose)
{
    if (lv_layer_top() == NULL) {
        return;
    }
    if (IsScreenOff()) {
        CloseScreenOff();
    }
    if (cover == NULL) {
        buttonColor = lv_color_hex(0x50535A);
        nameColor = lv_color_hex(0xFFFFFF);
        lv_obj_t *page = lv_obj_create(lv_layer_top());
        if (page == NULL) {
            return;
        }
        cover = page;
        lv_obj_set_width(page, 800);
        lv_obj_set_height(page, 480);
        lv_obj_clear_flag(page, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(page, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(page, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(page, 204, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_side(page, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(page, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *frame = lv_obj_create(page);
        if (frame == NULL) {
            lv_obj_del(cover);
            cover = NULL;
            return;
        }
        lv_obj_set_width(frame, 390);
        lv_obj_set_height(frame, 300);
        lv_obj_set_align(frame, LV_ALIGN_CENTER);
        lv_obj_clear_flag(frame, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(frame, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(frame, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(frame, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_side(frame, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *close = lv_btn_create(frame);
        if (close == NULL) {
            lv_obj_del(cover);
            cover = NULL;
            return;
        }
        lv_obj_set_width(close, 23);
        lv_obj_set_height(close, 23);
        lv_obj_set_x(close, -20);
        lv_obj_set_y(close, -2);
        lv_obj_add_flag(close, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(close, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(close, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(close, lv_color_hex(0x50535A), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(close, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_img_src(close, &ui_img_messagebox_23x23, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *titleLine = lv_label_create(frame);
        if (titleLine == NULL) {
            lv_obj_del(cover);
            cover = NULL;
            return;
        }
        lv_obj_set_width(titleLine, 330);
        lv_obj_set_height(titleLine, 35);
        lv_obj_set_x(titleLine, 8);
        lv_obj_set_y(titleLine, -2);
        lv_obj_set_style_text_color(titleLine, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(titleLine, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(titleLine, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(titleLine, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_long_mode(titleLine, LV_LABEL_LONG_SCROLL_CIRCULAR);
        lv_obj_t *textLine = lv_label_create(frame);
        if (textLine == NULL) {
            lv_obj_del(cover);
            cover = NULL;
            return;
        }
        lv_obj_set_width(textLine, 370);
        lv_obj_set_height(textLine, 90);
        lv_obj_set_x(textLine, -12);
        lv_obj_set_y(textLine, 48);
        lv_obj_set_style_text_color(textLine, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(textLine, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(textLine, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(textLine, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *button1 = lv_btn_create(frame);
        if (button1 == NULL) {
            lv_obj_del(cover);
            cover = NULL;
            return;
        }
        lv_obj_set_width(button1, 130);
        lv_obj_set_height(button1, 50);
        lv_obj_set_x(button1, -17);
        lv_obj_set_y(button1, 206);
        lv_obj_add_flag(button1, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(button1, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(button1, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(button1, lv_color_hex(0x50535A), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(button1, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(button1, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(button1, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_side(button1, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_color(button1, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_opa(button1, 255, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_width(button1, 2, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_t *name1 = lv_label_create(button1);
        if (name1 == NULL) {
            lv_obj_del(cover);
            cover = NULL;
            return;
        }
        lv_obj_set_width(name1, 110);
        lv_obj_set_height(name1, 35);
        lv_obj_set_align(name1, LV_ALIGN_CENTER);
        lv_label_set_long_mode(name1, LV_LABEL_LONG_SCROLL_CIRCULAR);
        lv_obj_set_style_text_font(name1, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_long_mode(name1, LV_LABEL_LONG_SCROLL_CIRCULAR);
        lv_obj_set_style_text_align(name1, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *button2 = lv_btn_create(frame);
        if (button2 == NULL) {
            lv_obj_del(cover);
            cover = NULL;
            return;
        }
        lv_obj_set_width(button2, 130);
        lv_obj_set_height(button2, 50);
        lv_obj_set_x(button2, 108);
        lv_obj_set_y(button2, 206);
        lv_obj_add_flag(button2, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(button2, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(button2, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(button2, lv_color_hex(0x50535A), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(button2, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(button2, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(button2, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_side(button2, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_color(button2, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_opa(button2, 255, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_width(button2, 2, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_t *name2 = lv_label_create(button2);
        if (name2 == NULL) {
            lv_obj_del(cover);
            cover = NULL;
            return;
        }
        lv_obj_set_width(name2, 110);
        lv_obj_set_height(name2, 35);
        lv_obj_set_align(name2, LV_ALIGN_CENTER);
        lv_label_set_long_mode(name2, LV_LABEL_LONG_SCROLL_CIRCULAR);
        lv_obj_set_style_text_font(name2, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_long_mode(name2, LV_LABEL_LONG_SCROLL_CIRCULAR);
        lv_obj_set_style_text_align(name2, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *button3 = lv_btn_create(frame);
        if (button3 == NULL) {
            lv_obj_del(cover);
            cover = NULL;
            return;
        }
        lv_obj_set_width(button3, 130);
        lv_obj_set_height(button3, 50);
        lv_obj_set_x(button3, 233);
        lv_obj_set_y(button3, 206);
        lv_obj_add_flag(button3, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(button3, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(button3, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(button3, lv_color_hex(0x50535A), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(button3, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(button3, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(button3, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_side(button3, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_color(button3, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_opa(button3, 255, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_width(button3, 2, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_t *name3 = lv_label_create(button3);
        if (name3 == NULL) {
            lv_obj_del(cover);
            cover = NULL;
            return;
        }
        lv_obj_set_width(name3, 110);
        lv_obj_set_height(name3, 35);
        lv_obj_set_align(name3, LV_ALIGN_CENTER);
        lv_label_set_long_mode(name3, LV_LABEL_LONG_SCROLL_CIRCULAR);
        lv_obj_set_style_text_font(name3, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_long_mode(name3, LV_LABEL_LONG_SCROLL_CIRCULAR);
        lv_obj_set_style_text_align(name3, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        box = frame;
        closeButton = close;
        titleLabel = titleLine;
        textLabel = textLine;
        buttons[0] = button1;
        names[0] = name1;
        buttons[1] = button2;
        names[1] = name2;
        buttons[2] = button3;
        names[2] = name3;
        lv_obj_add_event_cb(closeButton, PressClose, LV_EVENT_ALL, NULL);
        lv_obj_add_event_cb(button1, PressButton1, LV_EVENT_ALL, NULL);
        lv_obj_add_event_cb(button2, PressButton2, LV_EVENT_ALL, NULL);
        lv_obj_add_event_cb(button3, PressButton3, LV_EVENT_ALL, NULL);
    } else {
        lv_obj_clear_flag(cover, LV_OBJ_FLAG_HIDDEN);
    }
    if (titleLabel != NULL) {
        if (title != NULL && *title != '\0') {
            lv_label_set_text(titleLabel, title);
        } else {
            lv_label_set_text(titleLabel, "");
        }
    }
    if (titleLabel != NULL) {
        if (text != NULL && *text != '\0') {
            lv_obj_clear_flag(textLabel, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(textLabel, text);
        } else {
            lv_obj_add_flag(textLabel, LV_OBJ_FLAG_HIDDEN);
        }
    }
    for (int i = 0; i < 3; i++) {
        if (i < count) {
            if (names[i] != NULL) {
                if (buttonNames != NULL && buttonNames[i] != NULL) {
                    lv_label_set_text(names[i], buttonNames[i]);
                } else {
                    lv_label_set_text(names[i], "");
                }
            }
            if (buttonActions != NULL && buttonActions[i] != NULL) {
                actions[i] = buttonActions[i];
            } else {
                actions[i] = NULL;
            }
        } else {
            actions[i] = NULL;
        }
    }
    char hasText = 0;
    if (text != NULL && *text != '\0') {
        hasText = 1;
    }
    PlaceButtons(inRow, count, hasText);
    if (buttonActions == NULL || count <= 0) {
        withClose = 1;
    }
    if (withClose) {
        if (closeButton != NULL) {
            lv_obj_clear_flag(closeButton, LV_OBJ_FLAG_HIDDEN);
        }
    } else if (closeButton != NULL) {
        lv_obj_add_flag(closeButton, LV_OBJ_FLAG_HIDDEN);
    }
    if (lv_layer_top() != NULL) {
        lv_obj_add_flag(lv_layer_top(), LV_OBJ_FLAG_CLICKABLE);
    }
    HideSideBar();
}

void SetMessageboxBackground(lv_color_t color, lv_opa_t opacity)
{
    if (box != NULL) {
        lv_obj_set_style_bg_color(box, color, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(box, opacity, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
}

void SetMessageboxTextColor(lv_color_t color)
{
    if (titleLabel != NULL) {
        lv_obj_set_style_text_color(titleLabel, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (textLabel != NULL) {
        lv_obj_set_style_text_color(textLabel, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
}

void SetMessageboxTextBackground(lv_color_t color)
{
    if (titleLabel != NULL) {
        lv_obj_set_style_bg_color(titleLabel, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (textLabel != NULL) {
        lv_obj_set_style_bg_color(textLabel, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
}

void SetMessageboxButtonColor(int button, lv_color_t color)
{
    if (button > 2 || button < 0 || buttons[button] == NULL) {
        return;
    }
    lv_obj_set_style_bg_color(buttons[button], color, LV_PART_MAIN | LV_STATE_DEFAULT);
}

void SetMessageboxButtonTextColor(int button, lv_color_t color)
{
    if (button > 2 || button < 0 || buttons[button] == NULL) {
        return;
    }
    lv_obj_set_style_text_color(buttons[button], color, LV_PART_MAIN | LV_STATE_DEFAULT);
}

void ClearMessageboxBackground(void)
{
    if (box != NULL) {
        lv_obj_set_style_bg_color(box, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(box, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
}

void AllowMessageboxClose(bool allow)
{
    mayClose = allow;
}
