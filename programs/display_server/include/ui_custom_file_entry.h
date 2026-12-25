/* One entry of the file list: picture, name, time: part of display-server 1.1.8.0, by stock entry; stock does not
 * name the file. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_CUSTOM_FILE_ENTRY_H
#define UI_CUSTOM_FILE_ENTRY_H

#include <stdbool.h>

#include "lvgl/lvgl.h"

#include "lvgl_horizontal_screen_interface.h"

/* What the screen draws for one file or folder. */
typedef struct {
    lv_obj_t *parent; /* never set */
    lv_obj_t *panel;
    lv_obj_t *checkbox; /* 0x08 */
    lv_obj_t *picture;
    lv_obj_t *folderPicture;
    lv_obj_t *nameLabel; /* 0x14 */
    lv_obj_t *timeLabel;
    lv_obj_t *timePicture;
    lv_obj_t *printTimeLabel; /* 0x20 */
    lv_obj_t *weightPicture;
    lv_obj_t *weightLabel; /* 0x28 */
    int id;
    bool local;
    int kind;               /* 0x34: 1 a file, 2 a folder, 3 a 3mf file */
    unsigned int printTime; /* s */
    unsigned int weight;    /* g */
    char name[0x40];
    char materials[0x40];
    int nozzleTemp;
    int bedTemp;
    int problem; /* as in FileInfo */
} FileEntry;
_Static_assert(sizeof(FileEntry) == 0xcc, "stock size");

FileEntry *FileEntryCreate(lv_obj_t *parent, short x, short y, lv_event_cb_t pressed); /* 0x11ffa4 */
void FileEntrySetFile(FileEntry *entry, FileInfo file, bool local);                    /* 0x12086c */
void FileEntrySetFolder(FileEntry *entry, const char *name, const char *time, unsigned int id,
                        bool local);                 /* 0x120b28 */
const char *FileEntryGetName(FileEntry *entry);      /* 0x120c54 */
int FileEntryGetId(FileEntry *entry);                /* 0x120ccc: -1 without a name */
void FileEntryCheck(FileEntry *entry, bool checked); /* 0x121000: to copy or delete it */
bool FileEntryIsChecked(FileEntry *entry);           /* 0x121118 */

/* nobody calls these */
void FileEntryDelete(FileEntry *entry);                  /* 0x1206f4 */
void FileEntryClear(FileEntry *entry);                   /* 0x120754 */
bool FileEntryIsLocal(FileEntry *entry);                 /* 0x120c90 */
void FileEntryShowCheckbox(FileEntry *entry, bool show); /* 0x12108c */
void FileEntryShow(FileEntry *entry, bool show);         /* 0x121180 */

#endif
