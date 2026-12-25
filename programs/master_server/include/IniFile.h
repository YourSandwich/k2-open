/* The object behind which master-server 1.1.8.0 keeps the mINI library for the C files (the bridge at 0x1afbe4).
 * Names are ours (stock is stripped). GPLv3. */
#ifndef INIFILE_H
#define INIFILE_H

#include <stdbool.h>
#include <stddef.h>

typedef struct IniFile IniFile;           /* mINI::INIFile */
typedef struct IniStructure IniStructure; /* mINI::INIStructure */

typedef struct IniTool {
    IniFile *(*open)(const char *path);                                                      /* 0x1afb14 */
    void (*close)(IniFile *file);                                                            /* 0x1af914 */
    bool (*read)(IniFile *file, IniStructure *ini);                                          /* 0x1afd94 */
    bool (*generate)(IniFile *file, IniStructure *ini, bool pretty);                         /* 0x1afbdc */
    bool (*write)(IniFile *file, IniStructure *ini, bool pretty);                            /* 0x1afd9c */
    char *(*get)(IniStructure *ini, const char *section, const char *key);                   /* 0x1afd10: a copy */
    void (*set)(IniStructure *ini, const char *section, const char *key, const char *value); /* 0x1afc94 */
    IniStructure *(*create)(void);                                                           /* 0x1afb94 */
    void (*destroy)(IniStructure *ini);                                                      /* 0x1afc68 */
} IniTool;

#ifndef __cplusplus
_Static_assert(offsetof(IniTool, destroy) == 0x20, "stock offset");
#endif

#ifdef __cplusplus
extern "C" {
#endif
IniTool *IniToolCreate(void);       /* 0x1afbe4 */
void IniToolDestroy(IniTool *tool); /* 0x1afc60 */
#ifdef __cplusplus
}
#endif

#endif
