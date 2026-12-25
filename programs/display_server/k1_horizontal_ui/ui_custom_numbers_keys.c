/* The number keys: a field with the digits so far and fifteen keys, over the page that asked.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_custom_numbers_keys.c (0x1243b8-0x126864), 1:1 reference. GPLv3. */
#include "ui_custom_numbers_keys.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "logc.h"
#include "mystyle.h"
#include "stock_data.h"

static int highest = 9;
static int lowest;
static lv_obj_t *cover;
static lv_obj_t *pad;
static lv_obj_t *field;
static lv_obj_t *minusKey;
static lv_obj_t *pointKey;
static lv_obj_t *zeroKey;
static void (*whenEntered)(void *digits);
static void (*whenTouched)(int off);
static char question[200];
static int count;
static char digits[16];

static bool IsInRange(const char *text, unsigned short low, unsigned short high);

void HideNumberKeys(void)
{
    if (cover == NULL || lv_obj_has_flag(cover, LV_OBJ_FLAG_HIDDEN)) {
        return;
    }
    lv_obj_add_flag(cover, LV_OBJ_FLAG_HIDDEN);
}

static void PressKey(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    unsigned short key;
    float number;
    switch (code) {
    case LV_EVENT_CLICKED:
        if (whenTouched != NULL) {
            whenTouched(0);
        }
        key = (unsigned int)lv_event_get_user_data(e);
        switch (key) {
        case '0':
        case '1':
        case '2':
        case '3':
        case '4':
        case '5':
        case '6':
        case '7':
        case '8':
        case '9':
            if (count <= 9) {
                char *point = strchr(digits, '.');
                if (point != NULL) {
                    char *end = &digits[count];
                    if (end - point <= 3) {
                        digits[count++] = key;
                    }
                } else {
                    digits[count++] = key;
                }
                float value = atof(digits);
                if (lowest < 0) {
                    logcImpl(1, "k1_horizontal_ui/ui_custom_numbers_keys.c:78", "-----------min is %d, input %f ",
                             lowest, value);
                    if (value < (float)lowest) {
                        count--;
                        digits[count] = '\0';
                    } else if (highest > 0 && digits[0] != '-' && !IsInRange(digits, 0, highest)) {
                        count--;
                        digits[count] = '\0';
                    }
                } else if (!IsInRange(digits, lowest, highest)) {
                    count--;
                    digits[count] = '\0';
                }
                if (digits[0] == '\0') {
                    lv_label_set_text(field, question);
                } else {
                    lv_label_set_text(field, digits);
                }
            }
            break;
        case '.':
            if (count > 0) {
                if (count != 1 || digits[0] != '-') {
                    char *point = strchr(digits, '.');
                    if (point == NULL) {
                        digits[count++] = key;
                    }
                }
                lv_label_set_text(field, digits);
            }
            break;
        case '-':
            if (count == 0 && lowest < 0) {
                digits[count++] = key;
                lv_label_set_text(field, digits);
            }
            break;
        case 'B':
            if (count > 0) {
                count--;
                digits[count] = '\0';
                if (digits[0] == '\0') {
                    lv_label_set_text(field, question);
                } else {
                    lv_label_set_text(field, digits);
                }
            }
            break;
        case 'E':
            if (whenTouched != NULL) {
                whenTouched(0);
            }
            memset(digits, 0, sizeof(digits) - 1);
            count = 0;
            HideNumberKeys();
            break;
        case 'O':
            number = atof(digits);
            if (number > (float)highest || number < (float)lowest) {
                if (whenTouched != NULL) {
                    whenTouched(1);
                }
                memset(digits, 0, sizeof(digits) - 1);
                lv_label_set_text(field, "0");
                count = 0;
            } else {
                if (digits[0] != '\0' && whenEntered != NULL) {
                    whenEntered(digits);
                }
                memset(digits, 0, sizeof(digits) - 1);
                count = 0;
                HideNumberKeys();
            }
            break;
        default:
            break;
        }
        break;
    default:
        break;
    }
}

static bool IsInRange(const char *text, unsigned short low, unsigned short high)
{
    if (text == NULL || low > high) {
        return false;
    }
    char lowText[10] = {0};
    char highText[10] = {0};
    sprintf(lowText, "%d", low);
    sprintf(highText, "%d", high);
    int length = strlen(text);
    float number = atof(text);
    if (strncmp(text, lowText, length) < 0) {
        return false;
    }
    if (number > high) {
        return false;
    }
    return true;
}

void ShowNumberKeys(const char *title, int maximum, int minimum, void (*entered)(void *digits),
                    void (*touched)(int off), unsigned short x, unsigned short y, unsigned char kind)
{
    if (cover == NULL) {
        lv_obj_t *page = lv_obj_create(lv_scr_act());
        if (page == NULL) {
            return;
        }
        lv_obj_set_width(page, 800);
        lv_obj_set_height(page, 480);
        lv_obj_add_flag(page, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_clear_flag(page, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(page, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(page, lv_color_hex(0x050505), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(page, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(page, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(page, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_add_event_cb(page, PressKey, LV_EVENT_ALL, (void *)'E');
        lv_obj_t *keys = lv_obj_create(page);
        if (keys == NULL) {
            lv_obj_del(page);
            return;
        }
        lv_obj_set_width(keys, 480);
        lv_obj_set_height(keys, 480);
        lv_obj_clear_flag(keys, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(keys, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(keys, lv_color_hex(0x050505), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(keys, 200, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(keys, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        signed char left = 6;
        lv_obj_t *line = lv_obj_create(keys);
        if (line == NULL) {
            lv_obj_del(page);
            return;
        }
        lv_obj_set_width(line, 404);
        lv_obj_set_height(line, 70);
        lv_obj_clear_flag(line, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(line, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(line, lv_color_hex(0x050505), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(line, 200, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(line, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_radius(line, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(line, lv_color_hex(0x4C5057), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(line, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_x(line, left + 12);
        lv_obj_set_y(line, -5);
        lv_obj_t *text = lv_label_create(line);
        if (text == NULL) {
            lv_obj_del(page);
            return;
        }
        lv_obj_set_width(text, lv_pct(100));
        lv_obj_set_height(text, 30);
        lv_obj_set_align(text, LV_ALIGN_CENTER);
        lv_obj_set_style_text_color(text, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(text, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(text, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_recolor(text, true);
        signed char above = 25;
        lv_obj_t *key7 = lv_btn_create(keys);
        if (key7 == NULL) {
            lv_obj_del(page);
            return;
        }
        lv_obj_set_width(key7, 90);
        lv_obj_set_height(key7, 80);
        lv_obj_set_x(key7, left + 12);
        lv_obj_set_y(key7, above + 55);
        lv_obj_add_flag(key7, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(key7, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_bg_color(key7, lv_color_hex(0x4C5057), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(key7, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(key7, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(key7, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *face7 = lv_label_create(key7);
        if (face7 == NULL) {
            lv_obj_del(page);
            return;
        }
        lv_obj_set_width(face7, LV_SIZE_CONTENT);
        lv_obj_set_height(face7, LV_SIZE_CONTENT);
        lv_obj_set_align(face7, LV_ALIGN_CENTER);
        lv_label_set_text(face7, "7");
        lv_obj_set_style_text_font(face7, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *key8 = lv_btn_create(keys);
        if (key8 == NULL) {
            lv_obj_del(page);
            return;
        }
        lv_obj_set_width(key8, 90);
        lv_obj_set_height(key8, 80);
        lv_obj_set_x(key8, left + 117);
        lv_obj_set_y(key8, above + 55);
        lv_obj_add_flag(key8, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(key8, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_bg_color(key8, lv_color_hex(0x4C5057), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(key8, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(key8, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(key8, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *face8 = lv_label_create(key8);
        if (face8 == NULL) {
            lv_obj_del(page);
            return;
        }
        lv_obj_set_width(face8, LV_SIZE_CONTENT);
        lv_obj_set_height(face8, LV_SIZE_CONTENT);
        lv_obj_set_align(face8, LV_ALIGN_CENTER);
        lv_label_set_text(face8, "8");
        lv_obj_set_style_text_font(face8, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *key9 = lv_btn_create(keys);
        if (key9 == NULL) {
            lv_obj_del(page);
            return;
        }
        lv_obj_set_width(key9, 90);
        lv_obj_set_height(key9, 80);
        lv_obj_set_x(key9, left + 222);
        lv_obj_set_y(key9, above + 55);
        lv_obj_add_flag(key9, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(key9, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_bg_color(key9, lv_color_hex(0x4C5057), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(key9, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(key9, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(key9, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *face9 = lv_label_create(key9);
        if (face9 == NULL) {
            lv_obj_del(page);
            return;
        }
        lv_obj_set_width(face9, LV_SIZE_CONTENT);
        lv_obj_set_height(face9, LV_SIZE_CONTENT);
        lv_obj_set_align(face9, LV_ALIGN_CENTER);
        lv_label_set_text(face9, "9");
        lv_obj_set_style_text_font(face9, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *keyBack = lv_btn_create(keys);
        if (keyBack == NULL) {
            lv_obj_del(page);
            return;
        }
        lv_obj_set_width(keyBack, 90);
        lv_obj_set_height(keyBack, 80);
        lv_obj_set_x(keyBack, left + 327);
        lv_obj_set_y(keyBack, above + 55);
        lv_obj_add_flag(keyBack, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(keyBack, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_bg_color(keyBack, lv_color_hex(0x4C5057), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(keyBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(keyBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(keyBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *faceBack = lv_img_create(keyBack);
        if (faceBack == NULL) {
            lv_obj_del(page);
            return;
        }
        lv_img_set_src(faceBack, &ui_img_numbers_keys_39x26);
        lv_obj_set_width(faceBack, 39);
        lv_obj_set_height(faceBack, 26);
        lv_obj_set_align(faceBack, LV_ALIGN_CENTER);
        lv_obj_add_flag(faceBack, LV_OBJ_FLAG_ADV_HITTEST);
        lv_obj_clear_flag(faceBack, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_t *key4 = lv_btn_create(keys);
        if (key4 == NULL) {
            lv_obj_del(page);
            return;
        }
        lv_obj_set_width(key4, 90);
        lv_obj_set_height(key4, 80);
        lv_obj_set_x(key4, left + 12);
        lv_obj_set_y(key4, above + 150);
        lv_obj_add_flag(key4, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(key4, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_bg_color(key4, lv_color_hex(0x4C5057), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(key4, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(key4, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(key4, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *face4 = lv_label_create(key4);
        if (face4 == NULL) {
            lv_obj_del(page);
            return;
        }
        lv_obj_set_width(face4, LV_SIZE_CONTENT);
        lv_obj_set_height(face4, LV_SIZE_CONTENT);
        lv_obj_set_align(face4, LV_ALIGN_CENTER);
        lv_label_set_text(face4, "4");
        lv_obj_set_style_text_font(face4, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *key5 = lv_btn_create(keys);
        if (key5 == NULL) {
            lv_obj_del(page);
            return;
        }
        lv_obj_set_width(key5, 90);
        lv_obj_set_height(key5, 80);
        lv_obj_set_x(key5, left + 117);
        lv_obj_set_y(key5, above + 150);
        lv_obj_add_flag(key5, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(key5, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_bg_color(key5, lv_color_hex(0x4C5057), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(key5, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(key5, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(key5, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *face5 = lv_label_create(key5);
        if (face5 == NULL) {
            lv_obj_del(page);
            return;
        }
        lv_obj_set_width(face5, LV_SIZE_CONTENT);
        lv_obj_set_height(face5, LV_SIZE_CONTENT);
        lv_obj_set_align(face5, LV_ALIGN_CENTER);
        lv_label_set_text(face5, "5");
        lv_obj_set_style_text_font(face5, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *key6 = lv_btn_create(keys);
        if (key6 == NULL) {
            lv_obj_del(page);
            return;
        }
        lv_obj_set_width(key6, 90);
        lv_obj_set_height(key6, 80);
        lv_obj_set_x(key6, left + 222);
        lv_obj_set_y(key6, above + 150);
        lv_obj_add_flag(key6, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(key6, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_bg_color(key6, lv_color_hex(0x4C5057), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(key6, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(key6, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(key6, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *face6 = lv_label_create(key6);
        if (face6 == NULL) {
            lv_obj_del(page);
            return;
        }
        lv_obj_set_width(face6, LV_SIZE_CONTENT);
        lv_obj_set_height(face6, LV_SIZE_CONTENT);
        lv_obj_set_align(face6, LV_ALIGN_CENTER);
        lv_label_set_text(face6, "6");
        lv_obj_set_style_text_font(face6, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *keyEscape = lv_btn_create(keys);
        if (keyEscape == NULL) {
            lv_obj_del(page);
            return;
        }
        lv_obj_set_width(keyEscape, 90);
        lv_obj_set_height(keyEscape, 80);
        lv_obj_set_x(keyEscape, left + 327);
        lv_obj_set_y(keyEscape, above + 150);
        lv_obj_add_flag(keyEscape, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(keyEscape, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_bg_color(keyEscape, lv_color_hex(0x4C5057), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(keyEscape, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(keyEscape, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(keyEscape, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *faceEscape = lv_label_create(keyEscape);
        if (faceEscape == NULL) {
            lv_obj_del(page);
            return;
        }
        lv_obj_set_width(faceEscape, LV_SIZE_CONTENT);
        lv_obj_set_height(faceEscape, LV_SIZE_CONTENT);
        lv_obj_set_align(faceEscape, LV_ALIGN_CENTER);
        lv_label_set_text(faceEscape, "ESC");
        lv_obj_set_style_text_font(faceEscape, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *key1 = lv_btn_create(keys);
        if (key1 == NULL) {
            lv_obj_del(page);
            return;
        }
        lv_obj_set_width(key1, 90);
        lv_obj_set_height(key1, 80);
        lv_obj_set_x(key1, left + 12);
        lv_obj_set_y(key1, above + 245);
        lv_obj_add_flag(key1, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(key1, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_bg_color(key1, lv_color_hex(0x4C5057), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(key1, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(key1, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(key1, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *face1 = lv_label_create(key1);
        if (face1 == NULL) {
            lv_obj_del(page);
            return;
        }
        lv_obj_set_width(face1, LV_SIZE_CONTENT);
        lv_obj_set_height(face1, LV_SIZE_CONTENT);
        lv_obj_set_align(face1, LV_ALIGN_CENTER);
        lv_label_set_text(face1, "1");
        lv_obj_set_style_text_font(face1, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *key2 = lv_btn_create(keys);
        if (key2 == NULL) {
            lv_obj_del(page);
            return;
        }
        lv_obj_set_width(key2, 90);
        lv_obj_set_height(key2, 80);
        lv_obj_set_x(key2, left + 117);
        lv_obj_set_y(key2, above + 245);
        lv_obj_add_flag(key2, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(key2, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_bg_color(key2, lv_color_hex(0x4C5057), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(key2, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(key2, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(key2, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *face2 = lv_label_create(key2);
        if (face2 == NULL) {
            lv_obj_del(page);
            return;
        }
        lv_obj_set_width(face2, LV_SIZE_CONTENT);
        lv_obj_set_height(face2, LV_SIZE_CONTENT);
        lv_obj_set_align(face2, LV_ALIGN_CENTER);
        lv_label_set_text(face2, "2");
        lv_obj_set_style_text_font(face2, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *key3 = lv_btn_create(keys);
        if (key3 == NULL) {
            lv_obj_del(page);
            return;
        }
        lv_obj_set_width(key3, 90);
        lv_obj_set_height(key3, 80);
        lv_obj_set_x(key3, left + 222);
        lv_obj_set_y(key3, above + 245);
        lv_obj_add_flag(key3, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(key3, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_bg_color(key3, lv_color_hex(0x4C5057), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(key3, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(key3, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(key3, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *face3 = lv_label_create(key3);
        if (face3 == NULL) {
            lv_obj_del(page);
            return;
        }
        lv_obj_set_width(face3, LV_SIZE_CONTENT);
        lv_obj_set_height(face3, LV_SIZE_CONTENT);
        lv_obj_set_align(face3, LV_ALIGN_CENTER);
        lv_label_set_text(face3, "3");
        lv_obj_set_style_text_font(face3, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *keyPoint = lv_btn_create(keys);
        if (keyPoint == NULL) {
            lv_obj_del(page);
            return;
        }
        lv_obj_set_width(keyPoint, 90);
        lv_obj_set_height(keyPoint, 80);
        lv_obj_set_x(keyPoint, left + 117);
        lv_obj_set_y(keyPoint, above + 340);
        lv_obj_add_flag(keyPoint, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(keyPoint, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_bg_color(keyPoint, lv_color_hex(0x4C5057), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(keyPoint, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(keyPoint, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(keyPoint, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *facePoint = lv_label_create(keyPoint);
        if (facePoint == NULL) {
            lv_obj_del(page);
            return;
        }
        lv_obj_set_width(facePoint, LV_SIZE_CONTENT);
        lv_obj_set_height(facePoint, LV_SIZE_CONTENT);
        lv_obj_set_x(facePoint, 0);
        lv_obj_set_y(facePoint, -9);
        lv_obj_set_align(facePoint, LV_ALIGN_CENTER);
        lv_label_set_text(facePoint, ".");
        lv_obj_set_style_text_font(facePoint, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *key0 = lv_btn_create(keys);
        if (key0 == NULL) {
            lv_obj_del(page);
            return;
        }
        lv_obj_set_width(key0, 90);
        lv_obj_set_height(key0, 80);
        lv_obj_set_x(key0, left + 12);
        lv_obj_set_y(key0, above + 340);
        lv_obj_add_flag(key0, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(key0, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_bg_color(key0, lv_color_hex(0x4C5057), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(key0, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(key0, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(key0, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *face0 = lv_label_create(key0);
        if (face0 == NULL) {
            lv_obj_del(page);
            return;
        }
        lv_obj_set_width(face0, LV_SIZE_CONTENT);
        lv_obj_set_height(face0, LV_SIZE_CONTENT);
        lv_obj_set_align(face0, LV_ALIGN_CENTER);
        lv_label_set_text(face0, "0");
        lv_obj_set_style_text_font(face0, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *keyMinus = lv_btn_create(keys);
        if (keyMinus == NULL) {
            lv_obj_del(page);
            return;
        }
        lv_obj_set_width(keyMinus, 90);
        lv_obj_set_height(keyMinus, 80);
        lv_obj_set_x(keyMinus, left + 222);
        lv_obj_set_y(keyMinus, above + 340);
        lv_obj_add_flag(keyMinus, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(keyMinus, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_bg_color(keyMinus, lv_color_hex(0x4C5057), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(keyMinus, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(keyMinus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(keyMinus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *faceMinus = lv_img_create(keyMinus);
        if (faceMinus == NULL) {
            lv_obj_del(page);
            return;
        }
        lv_img_set_src(faceMinus, &ui_img_numbers_keys_22x4);
        lv_obj_set_width(faceMinus, LV_SIZE_CONTENT);
        lv_obj_set_height(faceMinus, LV_SIZE_CONTENT);
        lv_obj_set_align(faceMinus, LV_ALIGN_CENTER);
        lv_obj_add_flag(faceMinus, LV_OBJ_FLAG_ADV_HITTEST);
        lv_obj_clear_flag(faceMinus, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_t *keyOk = lv_btn_create(keys);
        if (keyOk == NULL) {
            lv_obj_del(page);
            return;
        }
        lv_obj_set_width(keyOk, 90);
        lv_obj_set_height(keyOk, 175);
        lv_obj_set_x(keyOk, left + 327);
        lv_obj_set_y(keyOk, above + 245);
        lv_obj_add_flag(keyOk, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(keyOk, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_bg_color(keyOk, lv_color_hex(0x4C5057), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(keyOk, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(keyOk, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(keyOk, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *faceOk = lv_label_create(keyOk);
        if (faceOk == NULL) {
            lv_obj_del(page);
            return;
        }
        lv_obj_set_width(faceOk, LV_SIZE_CONTENT);
        lv_obj_set_height(faceOk, LV_SIZE_CONTENT);
        lv_obj_set_align(faceOk, LV_ALIGN_CENTER);
        lv_label_set_text(faceOk, "OK");
        lv_obj_set_style_text_color(faceOk, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(faceOk, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(faceOk, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_add_event_cb(key0, PressKey, LV_EVENT_ALL, (void *)'0');
        lv_obj_add_event_cb(key1, PressKey, LV_EVENT_ALL, (void *)'1');
        lv_obj_add_event_cb(key2, PressKey, LV_EVENT_ALL, (void *)'2');
        lv_obj_add_event_cb(key3, PressKey, LV_EVENT_ALL, (void *)'3');
        lv_obj_add_event_cb(key4, PressKey, LV_EVENT_ALL, (void *)'4');
        lv_obj_add_event_cb(key5, PressKey, LV_EVENT_ALL, (void *)'5');
        lv_obj_add_event_cb(key6, PressKey, LV_EVENT_ALL, (void *)'6');
        lv_obj_add_event_cb(key7, PressKey, LV_EVENT_ALL, (void *)'7');
        lv_obj_add_event_cb(key8, PressKey, LV_EVENT_ALL, (void *)'8');
        lv_obj_add_event_cb(key9, PressKey, LV_EVENT_ALL, (void *)'9');
        lv_obj_add_event_cb(keyBack, PressKey, LV_EVENT_ALL, (void *)'B');
        lv_obj_add_event_cb(keyPoint, PressKey, LV_EVENT_ALL, (void *)'.');
        lv_obj_add_event_cb(keyMinus, PressKey, LV_EVENT_ALL, (void *)'-');
        lv_obj_add_event_cb(keyOk, PressKey, LV_EVENT_ALL, (void *)'O');
        lv_obj_add_event_cb(keyEscape, PressKey, LV_EVENT_ALL, (void *)'E');
        cover = page;
        pad = keys;
        field = text;
        zeroKey = key0;
        pointKey = keyPoint;
        minusKey = keyMinus;
    }
    memset(question, 0, sizeof(question));
    if (title != NULL) {
        snprintf(question, sizeof(question), "%s", title);
    }
    lv_obj_clear_flag(cover, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_parent(cover, lv_scr_act());
    lv_obj_set_x(pad, x);
    lv_obj_set_y(pad, y);
    lv_label_set_text(field, question);
    highest = maximum;
    lowest = minimum;
    whenEntered = entered;
    whenTouched = touched;
    if (kind != 0) {
        if (pointKey != NULL) {
            lv_obj_clear_flag(pointKey, LV_OBJ_FLAG_HIDDEN);
        }
        if (minusKey != NULL) {
            lv_obj_clear_flag(minusKey, LV_OBJ_FLAG_HIDDEN);
        }
        if (zeroKey != NULL) {
            lv_obj_set_width(zeroKey, 90);
        }
    } else {
        if (pointKey != NULL) {
            lv_obj_add_flag(pointKey, LV_OBJ_FLAG_HIDDEN);
        }
        if (minusKey != NULL) {
            lv_obj_add_flag(minusKey, LV_OBJ_FLAG_HIDDEN);
        }
        if (zeroKey != NULL) {
            lv_obj_set_width(zeroKey, 300);
        }
    }
}
