/* One entry of the file list: a file with picture, name, print time and weight, or a folder with name and date.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_custom_file_entry.c (0x11ff74-0x1211fc), 1:1 reference. GPLv3. */
#include "ui_custom_file_entry.h"

#include <stdio.h>
#include <string.h>

#include "lvgl_horizontal_screen_interface.h"
#include "mystyle.h"
#include "stock_data.h"

static void HideFileParts(FileEntry *entry);
static void HideFolderParts(FileEntry *entry);
static void ShowFileParts(FileEntry *entry);
static void ShowFolderParts(FileEntry *entry);

FileEntry *FileEntryCreate(lv_obj_t *parent, short x, short y, lv_event_cb_t pressed)
{
    FileEntry *entry = lv_mem_alloc(204);
    if (entry == NULL) {
        return NULL;
    }
    lv_obj_t *panel = lv_obj_create(parent);
    lv_obj_set_width(panel, 158);
    lv_obj_set_height(panel, 190);
    lv_obj_set_x(panel, x);
    lv_obj_set_y(panel, y);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x0E0E0E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panel, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panel, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(panel, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panel, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panel, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    entry->panel = panel;
    lv_obj_t *checkbox = lv_checkbox_create(panel);
    lv_checkbox_set_text(checkbox, "");
    lv_obj_set_width(checkbox, 26);
    lv_obj_set_height(checkbox, 26);
    lv_obj_set_x(checkbox, -14);
    lv_obj_set_y(checkbox, -14);
    lv_obj_add_flag(checkbox, LV_OBJ_FLAG_HIDDEN | LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    entry->checkbox = checkbox;
    lv_obj_set_style_radius(checkbox, 21, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(checkbox, lv_color_hex(0x0D0D0D), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(checkbox, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(checkbox, lv_color_hex(0x484848), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(checkbox, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(checkbox, 1, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(checkbox, 21, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(checkbox, lv_color_hex(0x484848), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(checkbox, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_t *image = lv_img_create(panel);
    lv_obj_set_width(image, 96);
    lv_obj_set_height(image, 96);
    lv_obj_set_x(image, 9);
    lv_obj_set_y(image, -10);
    lv_obj_clear_flag(image, LV_OBJ_FLAG_SCROLLABLE);
    lv_img_set_src(image, &ui_img_shared_96x96);
    entry->picture = image;
    lv_obj_t *labelName = lv_label_create(panel);
    lv_obj_set_width(labelName, 145);
    lv_obj_set_height(labelName, 60);
    lv_obj_set_x(labelName, -15);
    lv_obj_set_y(labelName, 90);
    lv_label_set_long_mode(labelName, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_color(labelName, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelName, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelName, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelName, lv_font18.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    entry->nameLabel = labelName;
    lv_obj_t *pictureTime = lv_img_create(panel);
    lv_img_set_src(pictureTime, &ui_img_shared_22x22_2);
    lv_obj_set_width(pictureTime, 22);
    lv_obj_set_height(pictureTime, 22);
    lv_obj_set_x(pictureTime, -20);
    lv_obj_set_y(pictureTime, 137);
    lv_obj_add_flag(pictureTime, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(pictureTime, LV_OBJ_FLAG_SCROLLABLE);
    entry->timePicture = pictureTime;
    lv_obj_t *pictureWeight = lv_img_create(panel);
    lv_img_set_src(pictureWeight, &ui_img_shared_22x22_1);
    lv_obj_set_width(pictureWeight, 22);
    lv_obj_set_height(pictureWeight, 22);
    lv_obj_set_x(pictureWeight, 61);
    lv_obj_set_y(pictureWeight, 137);
    lv_obj_add_flag(pictureWeight, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(pictureWeight, LV_OBJ_FLAG_SCROLLABLE);
    entry->weightPicture = pictureWeight;
    lv_obj_t *labelPrintTime = lv_label_create(panel);
    lv_obj_set_width(labelPrintTime, 65);
    lv_obj_set_height(labelPrintTime, LV_SIZE_CONTENT);
    lv_obj_set_x(labelPrintTime, 2);
    lv_obj_set_y(labelPrintTime, 139);
    lv_label_set_text(labelPrintTime, "");
    lv_obj_set_style_text_color(labelPrintTime, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelPrintTime, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelPrintTime, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelPrintTime, lv_font14.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    entry->printTimeLabel = labelPrintTime;
    lv_obj_t *labelWeight = lv_label_create(panel);
    lv_obj_set_width(labelWeight, 65);
    lv_obj_set_height(labelWeight, LV_SIZE_CONTENT);
    lv_obj_set_x(labelWeight, 84);
    lv_obj_set_y(labelWeight, 139);
    lv_label_set_text(labelWeight, "");
    lv_obj_set_style_text_color(labelWeight, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelWeight, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelWeight, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelWeight, lv_font14.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    entry->weightLabel = labelWeight;
    lv_obj_t *pictureFolder = lv_img_create(panel);
    lv_img_set_src(pictureFolder, &ui_img_FileEntry_64x50);
    lv_obj_set_width(pictureFolder, 64);
    lv_obj_set_height(pictureFolder, 50);
    lv_obj_set_x(pictureFolder, 25);
    lv_obj_set_y(pictureFolder, 19);
    lv_obj_add_flag(pictureFolder, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(pictureFolder, LV_OBJ_FLAG_SCROLLABLE);
    entry->folderPicture = pictureFolder;
    lv_obj_t *labelTime = lv_label_create(panel);
    lv_obj_set_width(labelTime, 150);
    lv_obj_set_height(labelTime, LV_SIZE_CONTENT);
    lv_obj_set_x(labelTime, -15);
    lv_obj_set_y(labelTime, 139);
    lv_label_set_long_mode(labelTime, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelTime, "");
    lv_obj_set_style_text_color(labelTime, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelTime, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelTime, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelTime, lv_font18.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    entry->timeLabel = labelTime;
    entry->kind = 1;
    entry->printTime = 0;
    entry->weight = 0;
    entry->local = 0;
    entry->id = 0;
    HideFolderParts(entry);
    lv_obj_add_event_cb(panel, pressed, LV_EVENT_ALL, entry);
    return entry;
}

void FileEntryDelete(FileEntry *entry)
{
    if (entry == NULL) {
        return;
    }
    if (entry->panel != NULL) {
        lv_obj_del(entry->panel);
    }
    lv_memset_00(entry, 204);
    lv_mem_free(entry);
}

void FileEntryClear(FileEntry *entry)
{
    if (entry == NULL) {
        return;
    }
    if (entry->picture != NULL) {
        lv_img_set_src(entry->picture, &ui_img_shared_96x96);
    }
    if (entry->timeLabel != NULL) {
        lv_label_set_text(entry->timeLabel, "");
    }
    if (entry->nameLabel != NULL) {
        lv_label_set_text(entry->nameLabel, "");
    }
    if (entry->weightLabel != NULL) {
        lv_label_set_text(entry->weightLabel, "");
    }
    if (entry->printTimeLabel != NULL) {
        lv_label_set_text(entry->printTimeLabel, "");
    }
    if (entry->checkbox != NULL) {
        lv_obj_clear_state(entry->checkbox, LV_STATE_CHECKED);
    }
}

void FileEntrySetFile(FileEntry *entry, FileInfo file, bool local)
{
    if (entry == NULL || entry->nameLabel == NULL) {
        return;
    }
    char *extension = strrchr(file.name, '.');
    if (extension != NULL) {
        *extension = 0;
    }
    strncpy(entry->name, file.name, sizeof(entry->name) - 1);
    lv_label_set_text(entry->nameLabel, entry->name);
    entry->id = file.id;
    entry->local = local;
    entry->kind = file.kind;
    strcpy(entry->materials, file.materials);
    entry->nozzleTemp = file.nozzleTemp;
    entry->bedTemp = file.bedTemp;
    entry->problem = file.problem;
    if (entry->printTimeLabel != NULL) {
        char text[20] = {0};
        unsigned int minutes = file.printTime / 60;
        sprintf(text, "%0dh%02dm", minutes / 60, minutes % 60);
        lv_label_set_text(entry->printTimeLabel, text);
        entry->printTime = file.printTime;
    }
    if (entry->weightLabel != NULL) {
        char text[20] = {0};
        sprintf(text, "%dg", file.weight);
        lv_label_set_text(entry->weightLabel, text);
        entry->weight = file.weight;
    }
    if (entry->picture != NULL) {
        if (strlen(file.picture) != 0) {
            char path[258] = {0};
            snprintf(path, sizeof(path), "%s:%s", "S", file.picture);
            lv_img_set_src(entry->picture, path);
        } else {
            lv_img_set_src(entry->picture, &ui_img_shared_96x96);
            lv_img_cache_invalidate_src(&ui_img_shared_96x96);
        }
    }
    ShowFileParts(entry);
    HideFolderParts(entry);
}

void FileEntrySetFolder(FileEntry *entry, const char *name, const char *time, unsigned int id, bool local)
{
    if (entry == NULL || entry->nameLabel == NULL) {
        return;
    }
    if (name == NULL) {
        lv_label_set_text(entry->nameLabel, "");
        strcpy(entry->name, "");
    } else {
        lv_label_set_text(entry->nameLabel, name);
        strncpy(entry->name, name, sizeof(entry->name) - 1);
    }
    entry->id = id;
    entry->local = local;
    entry->kind = 2;
    if (entry->timeLabel != NULL) {
        if (time != NULL) {
            lv_label_set_text(entry->timeLabel, time);
        } else {
            lv_label_set_text(entry->timeLabel, "");
        }
    }
    HideFileParts(entry);
    ShowFolderParts(entry);
}

const char *FileEntryGetName(FileEntry *entry)
{
    if (entry == NULL) {
        return NULL;
    }
    return entry->name;
}

bool FileEntryIsLocal(FileEntry *entry)
{
    if (entry == NULL) {
        return 1;
    }
    return entry->local;
}

int FileEntryGetId(FileEntry *entry)
{
    if (entry == NULL) {
        return -1;
    }
    const char *name = FileEntryGetName(entry);
    if (name == NULL || *name == '\0') {
        return -1;
    }
    return entry->id;
}

static void HideFileParts(FileEntry *entry)
{
    if (entry == NULL) {
        return;
    }
    if (entry->picture != NULL) {
        lv_obj_add_flag(entry->picture, LV_OBJ_FLAG_HIDDEN);
    }
    if (entry->weightPicture != NULL) {
        lv_obj_add_flag(entry->weightPicture, LV_OBJ_FLAG_HIDDEN);
    }
    if (entry->timePicture != NULL) {
        lv_obj_add_flag(entry->timePicture, LV_OBJ_FLAG_HIDDEN);
    }
    if (entry->printTimeLabel != NULL) {
        lv_obj_add_flag(entry->printTimeLabel, LV_OBJ_FLAG_HIDDEN);
    }
    if (entry->weightLabel != NULL) {
        lv_obj_add_flag(entry->weightLabel, LV_OBJ_FLAG_HIDDEN);
    }
    if (entry->checkbox != NULL) {
        lv_obj_add_flag(entry->checkbox, LV_OBJ_FLAG_HIDDEN);
    }
}

static void HideFolderParts(FileEntry *entry)
{
    if (entry == NULL) {
        return;
    }
    if (entry->folderPicture != NULL) {
        lv_obj_add_flag(entry->folderPicture, LV_OBJ_FLAG_HIDDEN);
    }
    if (entry->timeLabel != NULL) {
        lv_obj_add_flag(entry->timeLabel, LV_OBJ_FLAG_HIDDEN);
    }
}

static void ShowFileParts(FileEntry *entry)
{
    if (entry == NULL) {
        return;
    }
    if (entry->picture != NULL) {
        lv_obj_clear_flag(entry->picture, LV_OBJ_FLAG_HIDDEN);
    }
    if (entry->weightPicture != NULL) {
        lv_obj_clear_flag(entry->weightPicture, LV_OBJ_FLAG_HIDDEN);
    }
    if (entry->timePicture != NULL) {
        lv_obj_clear_flag(entry->timePicture, LV_OBJ_FLAG_HIDDEN);
    }
    if (entry->printTimeLabel != NULL) {
        lv_obj_clear_flag(entry->printTimeLabel, LV_OBJ_FLAG_HIDDEN);
    }
    if (entry->weightLabel != NULL) {
        lv_obj_clear_flag(entry->weightLabel, LV_OBJ_FLAG_HIDDEN);
    }
}

static void ShowFolderParts(FileEntry *entry)
{
    if (entry == NULL) {
        return;
    }
    if (entry->folderPicture != NULL) {
        lv_obj_clear_flag(entry->folderPicture, LV_OBJ_FLAG_HIDDEN);
    }
    if (entry->timeLabel != NULL) {
        lv_obj_clear_flag(entry->timeLabel, LV_OBJ_FLAG_HIDDEN);
    }
}

void FileEntryCheck(FileEntry *entry, bool checked)
{
    if (entry == NULL || entry->checkbox == NULL || entry->kind == 2) {
        return;
    }
    if (checked) {
        lv_obj_add_state(entry->checkbox, LV_STATE_CHECKED);
    } else {
        lv_obj_clear_state(entry->checkbox, LV_STATE_CHECKED);
    }
}

void FileEntryShowCheckbox(FileEntry *entry, bool show)
{
    if (entry == NULL || entry->checkbox == NULL || entry->kind == 2) {
        return;
    }
    if (show) {
        lv_obj_clear_flag(entry->checkbox, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(entry->checkbox, LV_OBJ_FLAG_HIDDEN);
    }
}

bool FileEntryIsChecked(FileEntry *entry)
{
    if (entry == NULL || entry->checkbox == NULL || entry->kind == 2) {
        return 0;
    }
    return lv_obj_has_state(entry->checkbox, LV_STATE_CHECKED);
}

void FileEntryShow(FileEntry *entry, bool show)
{
    if (entry == NULL || entry->panel == NULL) {
        return;
    }
    if (show) {
        lv_obj_clear_flag(entry->panel, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(entry->panel, LV_OBJ_FLAG_HIDDEN);
    }
}
