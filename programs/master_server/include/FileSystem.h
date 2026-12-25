/* The object behind which master-server 1.1.8.0 keeps cpp_tool/fs.cpp for the C files (utils/FileSystem.cpp, by stock
 * entry). ReadEachLineFromTextFile is stock's name, the others are made up. GPLv3. */
#ifndef FILESYSTEM_H
#define FILESYSTEM_H

#include <stdbool.h>
#include <stddef.h>

/* Texts handed out (**text, **data, the names) are from new[]. sync: on the disk when the call returns. */
typedef struct FileSystem {
    bool (*exists)(const char *path);                                             /* 0x1aec74 */
    bool (*readText)(const char *path, char **text);                              /* 0x1aecb8 */
    bool (*readEachLine)(const char *path, void (*take)(const char *line));       /* 0x1af208 */
    bool (*writeText)(const char *path, const char *text, bool sync);             /* 0x1aed48 */
    bool (*appendText)(const char *path, const char *text, bool sync);            /* 0x1aedbc */
    bool (*readBinary)(const char *path, char **data);                            /* 0x1aee30 */
    bool (*writeBinary)(const char *path, const char *data, bool sync);           /* 0x1aeec0 */
    bool (*write)(const char *path, const void *data, size_t size, bool sync);    /* 0x1aebcc */
    bool (*append)(const char *path, const void *data, size_t size, bool sync);   /* 0x1aebd0 */
    bool (*removeFile)(const char *path);                                         /* 0x1aef34 */
    bool (*createSymbolicLink)(const char *target, const char *path);             /* 0x1aef7c */
    bool (*createHardLink)(const char *target, const char *path);                 /* 0x1aefec */
    bool (*isDirectory)(const char *path);                                        /* 0x1af05c */
    bool (*createDirectories)(const char *path);                                  /* 0x1af0a0 */
    bool (*removeDirectory)(const char *path);                                    /* 0x1af0e8 */
    char *(*getFileName)(const char *path);                                       /* 0x1af130 */
    char *(*getDirectoryName)(const char *path);                                  /* 0x1af19c */
    bool (*isDirEmpty)(const char *path);                                         /* 0x1aebd4 */
    int (*countFiles)(const char *path, const char *suffix);                      /* 0x1aebd8: -1 when it does not open */
} FileSystem;

#ifdef __cplusplus
extern "C" {
#else
_Static_assert(offsetof(FileSystem, countFiles) == 0x48, "stock offset");
#endif

FileSystem *FileSystemCreate(void);        /* 0x1af284 */
void FileSystemDestroy(FileSystem *files); /* 0x1af378 */

#ifdef __cplusplus
}
#endif

#endif
