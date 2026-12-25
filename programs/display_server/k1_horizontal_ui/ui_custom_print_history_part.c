/* One print in the list of printed files. A press fetches the file, to print it again.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_custom_print_history_part.c (0x126864-0x127440), 1:1 reference. GPLv3. */
#include "ui_custom_print_history_part.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "commu_thread.h"
#include "custom.h"
#include "FileManager.h"
#include "language.h"
#include "logc.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui_screen_PrintHome.h"
#include "ui_Screen_Widgets.h"

static void HistoryPartPrintAgain(lv_event_t *e);

static void ui_event_HistoryPart(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        HistoryPartPrintAgain(e);
    }
}

HistoryPart *HistoryPartCreate(lv_obj_t *parent, short x, short y)
{
    HistoryPart *part = lv_mem_alloc(36);
    if (part == NULL) {
        return NULL;
    }
    lv_obj_t *panel = lv_obj_create(parent);
    lv_obj_set_width(panel, 696);
    lv_obj_set_height(panel, 96);
    lv_obj_set_x(panel, x);
    lv_obj_set_y(panel, y);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panel, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panel, 0, 0);
    part->parent = parent;
    part->panel = panel;
    lv_obj_t *image = lv_img_create(panel);
    lv_obj_set_width(image, 96);
    lv_obj_set_height(image, 96);
    lv_obj_set_x(image, 0);
    lv_obj_set_y(image, 0);
    lv_obj_add_flag(image, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(image, LV_OBJ_FLAG_SCROLLABLE);
    part->image = image;
    lv_obj_t *label = lv_label_create(panel);
    lv_obj_set_width(label, 200);
    lv_obj_set_height(label, 36);
    lv_obj_set_x(label, 100);
    lv_obj_set_y(label, 30);
    lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
    lv_label_set_text(label, "");
    lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(label, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(label, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    part->nameLabel = label;
    lv_obj_t *label3 = lv_label_create(panel);
    lv_obj_set_width(label3, 180);
    lv_obj_set_height(label3, 36);
    lv_obj_set_x(label3, 302);
    lv_obj_set_y(label3, 30);
    lv_label_set_long_mode(label3, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(label3, "");
    lv_obj_set_style_text_color(label3, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(label3, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(label3, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(label3, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    part->timeLabel = label3;
    lv_obj_t *label4 = lv_label_create(panel);
    lv_obj_set_width(label4, 120);
    lv_obj_set_height(label4, 36);
    lv_obj_set_x(label4, 476);
    lv_obj_set_y(label4, 30);
    lv_label_set_long_mode(label4, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(label4, "");
    lv_obj_set_style_text_color(label4, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(label4, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(label4, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(label4, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    part->durationLabel = label4;
    lv_obj_t *image3 = lv_img_create(panel);
    char text[256] = {0};
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "state_normal.png");
    lv_img_set_src(image3, text);
    lv_obj_set_width(image3, LV_SIZE_CONTENT);
    lv_obj_set_height(image3, LV_SIZE_CONTENT);
    lv_obj_align(image3, LV_ALIGN_RIGHT_MID, -20, 0);
    lv_obj_add_flag(image3, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(image3, LV_OBJ_FLAG_SCROLLABLE);
    part->stateImage = image3;
    part->id = 0;
    lv_obj_add_event_cb(part->panel, ui_event_HistoryPart, LV_EVENT_ALL, part);
    return part;
}

static void HistoryPartCloseMsgbox(void)
{
    CloseSelftestMsgbox();
}

static void HistoryPartPrintAgain(lv_event_t *e)
{
    if (!IsPrintIdle()) {
        logcImpl(1, "k1_horizontal_ui/ui_custom_print_history_part.c:119",
                 "history page:machine state is print %d,don't start the print", systemState.printState);
        ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
        return;
    }
    if (e != NULL) {
        unsigned char language = GetLanguage();
        HistoryPart *part = lv_event_get_user_data(e);
        if (part == NULL) {
            return;
        }
        if (part->id <= 0) {
            MsgboxAction actions[2] = {HistoryPartCloseMsgbox, NULL};
            ShowSelftestMsgbox(textWarning[language], textUnableToOpenRecordDetails[language], textOK_2[language], NULL,
                               actions);
            return;
        } else {
            if (!part->exists) {
                ShowMsgbox(textTheFileDoesNotExist[language], NULL, 1000, lv_scr_act());
                return;
            }
            char text[32] = {0};
            snprintf(text, sizeof(text), "22\t%d", part->id);
            GetPrinterItem(UI_GET_DEV_GCODE_FILE_PATH, strlen(text), text);
            logcImpl(1, "k1_horizontal_ui/ui_custom_print_history_part.c:154", "send the history index to print");
        }
    }
}

void HistoryPartDelete(HistoryPart *part)
{
    if (part == NULL) {
        return;
    }
    if (part->panel != NULL) {
        lv_obj_del(part->panel);
        part->panel = NULL;
    }
    lv_memset_00(part, 36);
    lv_mem_free(part);
}

void HistoryPartSetFile(HistoryPart *part, int id, const char *picture, char *name, long long time, int duration,
                        bool good, bool exists)
{
    if (part == NULL) {
        return;
    } else {
        part->id = id;
        part->exists = exists;
        if (part->nameLabel != NULL) {
            if (name != NULL && *name != '\0') {
                char *dot = strrchr(name, '.');
                if (dot != NULL) {
                    *dot = 0;
                }
                lv_label_set_text(part->nameLabel, name);
            } else {
                lv_label_set_text(part->nameLabel, "");
            }
        }
        if (part->image != NULL) {
            if (picture == NULL || *picture == '\0') {
                lv_img_set_src(part->image, &ui_img_shared_96x96);
            } else {
                char text[258] = {0};
                snprintf(text, sizeof(text), "%s:%s", "S", picture);
                lv_img_set_src(part->image, text);
            }
        }
        if (part->durationLabel != NULL) {
            int minutes = duration / 60;
            char text[20] = {0};
            sprintf(text, "%dh%0dm", minutes / 60, minutes % 60);
            lv_label_set_text(part->durationLabel, text);
        }
        if (part->stateImage != NULL) {
            char text[256] = {0};
            if (good) {
                snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "state_normal.png");
            } else {
                snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "state_error.png");
            }
            lv_img_set_src(part->stateImage, text);
        }
        if (part->timeLabel != NULL) {
            time_t start = time;
            struct tm *date = localtime(&start);
            char text[20] = {0};
            snprintf(text, sizeof(text), "%d/%02d/%02d %02d:%02d", date->tm_year + 1900, date->tm_mon + 1,
                     date->tm_mday, date->tm_hour, date->tm_min);
            lv_label_set_text(part->timeLabel, text);
        }
        return;
    }
}

void HistoryPartSetPrintFile(char *path)
{
    PrintHomeSetFile(path);
}

void HistoryPartShowLanguage(HistoryPart *part)
{
    (void)part;
}
