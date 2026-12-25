/* A drop-down list of our own drawing, used by several pages: a box with the chosen line, and a list that opens below it.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_custom_dropdown.c (0x1211fc-0x122bc0), 1:1 reference. GPLv3. */
#include "ui_custom_dropdown.h"

#include <stdlib.h>
#include <string.h>

#include "return_nothing.h"
#include "stock_data.h"

/* Stock has functions with a result that end without one. */
#pragma GCC diagnostic ignored "-Wreturn-type"

static void DropdownBoxEvent(lv_event_t *e);
static void DropdownListEvent(lv_event_t *e);
static void DropdownOptionEvent(lv_event_t *e);
static void DropdownOpen(Dropdown *dropdown);
static void DropdownClose(Dropdown *dropdown);
static bool DropdownIsOpen(Dropdown *dropdown);

static void DropdownRaise(lv_obj_t *obj)
{
    lv_obj_t *parent = lv_obj_get_parent(obj);
    lv_obj_move_to_index(obj, lv_obj_get_child_cnt(parent) - 1);
}

static void DropdownUncheck(DropdownList *list)
{
    if (list == NULL || list->panel == NULL || lv_obj_get_child_cnt(list->panel) == 0)
        return;
    short childCnt = lv_obj_get_child_cnt(list->panel);
    for (int i = 0; i < childCnt; i++) {
        lv_obj_t *child = lv_obj_get_child(list->panel, i);
        if (child != NULL)
            lv_obj_clear_state(child, LV_STATE_CHECKED);
    }
    return;
}

static void DropdownCheck(DropdownList *list, unsigned short index)
{
    if (list == NULL || list->panel == NULL || lv_obj_get_child_cnt(list->panel) <= index)
        return;
    int childCnt = lv_obj_get_child_cnt(list->panel);
    LV_UNUSED(childCnt);
    DropdownUncheck(list);
    lv_obj_t *child = lv_obj_get_child(list->panel, index);
    lv_obj_add_state(child, LV_STATE_CHECKED);
}

void DropdownSetText(Dropdown *dropdown, const char *text)
{
    if (dropdown == NULL || dropdown->box == NULL || text == NULL)
        return;
    lv_obj_t *box = dropdown->box;
    if (box != NULL) {
        lv_obj_t *child = lv_obj_get_child(box, 1);
        if (child != NULL)
            lv_label_set_text(child, text);
    }
}

void DropdownSetPos(Dropdown *dropdown, short x, short y, unsigned char align)
{
    if (dropdown == NULL || dropdown->list == NULL || dropdown->box == NULL)
        return;
    lv_obj_set_align(dropdown->box, align);
    lv_obj_set_x(dropdown->box, x);
    lv_obj_set_y(dropdown->box, y);
    DropdownList *list = dropdown->list;
    if (list->panel != NULL)
        lv_obj_align_to(list->panel, dropdown->box, LV_ALIGN_OUT_BOTTOM_RIGHT, 0, 0);
}

void DropdownSetBorder(Dropdown *dropdown, lv_color_t color, short width)
{
    if (dropdown == NULL || dropdown->box == NULL)
        return;
    lv_obj_set_style_border_color(dropdown->box, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(dropdown->box, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(dropdown->box, width, LV_PART_MAIN | LV_STATE_DEFAULT);
}

void DropdownSetListWidth(Dropdown *dropdown, unsigned short width, bool above)
{
    if (dropdown == NULL || dropdown->list == NULL)
        return;
    DropdownList *list = dropdown->list;
    if (list->panel == NULL)
        return;
    lv_obj_set_width(list->panel, width);
    if (dropdown->box == NULL)
        return;
    if (above) {
        lv_obj_align_to(list->panel, dropdown->box, LV_ALIGN_OUT_BOTTOM_RIGHT, 0, 0);
    } else {
        lv_obj_align_to(list->panel, dropdown->box, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 0);
    }
}

void DropdownSetListHeight(Dropdown *dropdown, unsigned short height)
{
    if (dropdown == NULL || dropdown->list == NULL)
        return;
    DropdownList *list = dropdown->list;
    if (list->panel == NULL)
        return;
    lv_obj_set_height(list->panel, height);
}

const char *DropdownGetText(Dropdown *dropdown)
{
    if (dropdown == NULL || dropdown->list == NULL)
        return "";
    DropdownList *list = dropdown->list;
    if (list->panel == NULL)
        return "";
    if ((unsigned int)dropdown->selected >= lv_obj_get_child_cnt(list->panel))
        return "";
    char *text = "";
    lv_obj_t *option = lv_obj_get_child(list->panel, dropdown->selected);
    if (lv_obj_get_child(option, 0) != NULL) {
        lv_obj_t *label = lv_obj_get_child(option, 0);
        text = lv_label_get_text(label);
    }
    return text;
}

void DropdownSelect(Dropdown *dropdown, unsigned short index)
{
    if (dropdown == NULL || dropdown->list == NULL || dropdown->box == NULL)
        return;
    DropdownList *list = dropdown->list;
    if (list->panel == NULL)
        return;
    if (index >= lv_obj_get_child_cnt(list->panel))
        return;
    lv_obj_t *option = lv_obj_get_child(list->panel, index);
    if (lv_obj_get_child(option, 0) != NULL) {
        DropdownCheck(list, index);
        lv_obj_t *label = lv_obj_get_child(option, 0);
        char *text = lv_label_get_text(label);
        dropdown->selected = index;
        DropdownSetText(dropdown, text);
    }
}

static void DropdownClear(DropdownList *list)
{
    if (list == NULL || list->panel == NULL)
        return;
    lv_obj_clean(list->panel);
    Dropdown *owner = list->owner;
    if (owner != NULL) {
        owner->last = -1;
        owner->selected = -1;
        DropdownSetText(owner, "");
    }
}

static int DropdownAddOption(DropdownList *list, unsigned short width, const char *text, const lv_font_t *font,
                             lv_color_t color, lv_color_t colorChecked, lv_color_t colorText)
{
    if (list == NULL || list->panel == NULL || text == NULL || font == NULL)
        return -1;
    unsigned char padding = 3;
    unsigned short height = font->line_height + padding * 2;
    lv_obj_t *panel = lv_obj_create(list->panel);
    lv_obj_set_width(panel, width);
    lv_obj_set_height(panel, height);
    lv_obj_set_style_radius(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panel, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panel, padding, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panel, colorChecked, LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(panel, 255, LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(panel, colorChecked, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(panel, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_scrollbar_mode(panel, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_scroll_dir(panel, LV_DIR_HOR);
    lv_obj_add_flag(panel, LV_OBJ_FLAG_CHECKABLE);
    lv_obj_add_flag(panel, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_t *label = lv_label_create(panel);
    lv_obj_set_width(label, lv_pct(100));
    lv_label_set_long_mode(label, LV_LABEL_LONG_SCROLL);
    lv_obj_set_height(label, lv_pct(100));
    lv_label_set_text(label, text);
    lv_obj_set_style_text_color(label, colorText, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(panel, DropdownOptionEvent, LV_EVENT_ALL, list);
    return 0;
}

int DropdownSetOptions(Dropdown *dropdown, DropdownOption *options, int count)
{
    if (dropdown == NULL || dropdown->list == NULL || dropdown->font == NULL)
        return -1;
    DropdownList *list = dropdown->list;
    if (list->panel == NULL || list->owner == NULL)
        return -1;
    DropdownClear(list);
    if (options == NULL || count < 0)
        RETURN_NOTHING;
    int shown = -1;
    lv_coord_t width = lv_obj_get_width(list->panel) - 2;
    lv_coord_t height = dropdown->font->line_height + 6;
    lv_color_t color = lv_obj_get_style_bg_color(list->panel, 0);
    const char *first = NULL;
    LV_UNUSED(first);
    for (int i = 0; i < count; i++) {
        char *text = options[i];
        if (text != NULL && *text != '\0' &&
            DropdownAddOption(list, width, text, dropdown->font, color, lv_color_hex(0x17CC5F),
                              lv_color_hex(0xFFFFFF)) >= 0) {
            if (shown < 0) {
                shown = 0;
                first = text;
            }
            lv_obj_t *child = lv_obj_get_child(list->panel, shown);
            if (child != NULL)
                lv_obj_set_y(child, height * shown + 10);
            shown++;
        }
    }
    if (shown > 0) {
        int listHeight = shown * 30 + 20;
        if (shown > 4)
            listHeight = 170;
        lv_obj_set_height(list->panel, listHeight);
        lv_obj_add_flag(list->panel, LV_OBJ_FLAG_HIDDEN);
    }
}

signed char DropdownSelectText(Dropdown *dropdown, const char *text)
{
    signed char ret = -1;
    if (dropdown == NULL || dropdown->list == NULL || text == NULL || *text == '\0')
        return -1;
    DropdownList *list = dropdown->list;
    if (list->panel == NULL)
        return -1;
    char childCnt = lv_obj_get_child_cnt(list->panel);
    for (int i = 0; i < childCnt; i++) {
        lv_obj_t *option = lv_obj_get_child(list->panel, i);
        lv_obj_t *label = lv_obj_get_child(option, 0);
        if (label == NULL)
            continue;
        if (strcmp(lv_label_get_text(label), text) == 0) {
            ret = i;
            break;
        }
    }
    return ret;
}

Dropdown *DropdownCreate(lv_obj_t *parent, unsigned short width, const lv_font_t *font, lv_color_t color)
{
    if (parent == NULL || font == NULL)
        RETURN_NOTHING;
    Dropdown *dropdown = malloc(sizeof(Dropdown));
    DropdownList *list = malloc(sizeof(DropdownList));
    if (dropdown == NULL)
        return dropdown;
    if (list == NULL) {
        free(dropdown);
        RETURN_NOTHING;
    }
    dropdown->list = list;
    dropdown->font = font;
    unsigned short height = font->line_height + 20;
    lv_obj_t *box = lv_obj_create(parent);
    lv_obj_set_width(box, width);
    lv_obj_set_height(box, height);
    lv_obj_set_style_radius(box, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(box, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(box, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(box, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(box, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(box, LV_OBJ_FLAG_CLICK_FOCUSABLE);
    dropdown->box = box;
    dropdown->last = -1;
    dropdown->selected = -1;
    lv_obj_add_event_cb(box, DropdownBoxEvent, LV_EVENT_ALL, dropdown);
    lv_obj_t *arrow = lv_img_create(box);
    lv_img_set_src(arrow, &ui_img_shared_21x18);
    lv_obj_set_width(arrow, LV_SIZE_CONTENT);
    lv_obj_set_height(arrow, LV_SIZE_CONTENT);
    lv_obj_add_flag(arrow, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_clear_flag(arrow, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_align(arrow, LV_ALIGN_RIGHT_MID);
    lv_obj_set_x(arrow, -12);
    lv_obj_update_layout(arrow);
    lv_coord_t arrowWidth = lv_obj_get_width(arrow);
    lv_obj_t *label = lv_label_create(box);
    lv_obj_set_width(label, width - arrowWidth - 30);
    lv_obj_set_height(label, font->line_height);
    lv_label_set_text(label, "");
    lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(label, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(label, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(label, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_long_mode(label, LV_LABEL_LONG_CLIP);
    lv_obj_set_align(label, LV_ALIGN_LEFT_MID);
    lv_obj_set_x(label, 3);
    lv_coord_t listHeight = font->line_height + 10;
    lv_obj_t *panel = lv_obj_create(parent);
    lv_obj_set_width(panel, width);
    lv_obj_set_height(panel, listHeight);
    lv_obj_set_style_radius(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panel, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_scrollbar_mode(panel, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_scroll_dir(panel, LV_DIR_VER);
    lv_obj_add_flag(panel, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(panel, LV_OBJ_FLAG_CLICK_FOCUSABLE | LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_align_to(panel, box, LV_ALIGN_OUT_BOTTOM_RIGHT, 0, 0);
    list->panel = panel;
    list->owner = dropdown;
    lv_obj_add_event_cb(panel, DropdownListEvent, LV_EVENT_ALL, list);
    return dropdown;
}

void DropdownDelete(Dropdown *dropdown, unsigned char objects)
{
    if (dropdown == NULL)
        return;
    DropdownList *list = dropdown->list;
    dropdown->list = NULL;
    if (objects != 0 && dropdown->box != NULL)
        lv_obj_del(dropdown->box);
    dropdown->box = NULL;
    dropdown->font = NULL;
    dropdown->selected = 0;
    dropdown->last = dropdown->selected;
    free(dropdown);
    if (list == NULL)
        return;
    list->owner = NULL;
    if (objects != 0 && list->panel != NULL)
        lv_obj_del(list->panel);
    list->panel = NULL;
    free(list);
    return;
}

static void DropdownBoxEvent(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    lv_obj_t *label = lv_obj_get_child(target, 1);
    LV_UNUSED(label);
    Dropdown *dropdown = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        if (dropdown == NULL || dropdown->list == NULL)
            return;
        DropdownList *list = dropdown->list;
        if (list->panel == NULL)
            return;
        if (!DropdownIsOpen(dropdown)) {
            DropdownOpen(dropdown);
            DropdownRaise(list->panel);
        } else {
            DropdownClose(dropdown);
        }
    } else if (code == LV_EVENT_DEFOCUSED) {
        DropdownClose(dropdown);
    }
}

static void DropdownListEvent(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    DropdownList *list = lv_event_get_user_data(e);
    if (code == LV_EVENT_FOCUSED) {
        if (list == NULL || list->owner == NULL)
            return;
        Dropdown *dropdown = list->owner;
        if (!DropdownIsOpen(dropdown))
            DropdownOpen(dropdown);
    } else if (code == LV_EVENT_DEFOCUSED) {
        if (list == NULL || list->owner == NULL)
            return;
        Dropdown *dropdown = list->owner;
        DropdownClose(dropdown);
    }
}

static void DropdownOptionEvent(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    lv_obj_t *child = lv_obj_get_child(target, 0);
    DropdownList *list = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        if (list == NULL || list->panel == NULL)
            return;
        short childCnt = lv_obj_get_child_cnt(list->panel);
        short index = -1;
        for (int i = 0; i < childCnt; i++) {
            lv_obj_t *option = lv_obj_get_child(list->panel, i);
            if (option != NULL && option == target)
                index = i;
        }
        if (child != NULL && index >= 0 && list->owner != NULL) {
            lv_obj_add_state(target, LV_STATE_CHECKED);
            DropdownSelect(list->owner, index);
            Dropdown *dropdown = list->owner;
            if (dropdown != NULL && dropdown->box != NULL)
                lv_event_send(dropdown->box, LV_EVENT_VALUE_CHANGED, dropdown);
        }
        DropdownClose(list->owner);
    }
}

void DropdownSetListColor(Dropdown *dropdown, lv_color_t color)
{
    if (dropdown == NULL || dropdown->list == NULL)
        return;
    DropdownList *list = dropdown->list;
    if (list->panel == NULL)
        return;
    lv_obj_set_style_bg_color(list->panel, color, LV_PART_MAIN | LV_STATE_DEFAULT);
}

void DropdownSetChanged(Dropdown *dropdown, lv_event_cb_t changed)
{
    if (dropdown == NULL || dropdown->box == NULL)
        return;
    lv_obj_add_event_cb(dropdown->box, changed, LV_EVENT_VALUE_CHANGED, dropdown);
}

static void DropdownOpen(Dropdown *dropdown)
{
    if (dropdown == NULL || dropdown->list == NULL)
        return;
    DropdownList *list = dropdown->list;
    if (list->panel != NULL)
        lv_obj_clear_flag(list->panel, LV_OBJ_FLAG_HIDDEN);
}

static void DropdownClose(Dropdown *dropdown)
{
    if (dropdown == NULL || dropdown->list == NULL)
        return;
    DropdownList *list = dropdown->list;
    if (list->panel != NULL)
        lv_obj_add_flag(list->panel, LV_OBJ_FLAG_HIDDEN);
}

static bool DropdownIsOpen(Dropdown *dropdown)
{
    if (dropdown == NULL || dropdown->list == NULL)
        return false;
    DropdownList *list = dropdown->list;
    if (list->panel == NULL)
        return false;
    return !lv_obj_has_flag(list->panel, LV_OBJ_FLAG_HIDDEN);
}
