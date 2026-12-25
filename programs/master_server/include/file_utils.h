/* What other parts ask master-server 1.1.8.0's utils/file_utils.cpp; the name is stock's own (in its log text). GPLv3. */
#ifndef FILE_UTILS_H
#define FILE_UTILS_H

#ifdef __cplusplus
extern "C" {
#endif

/* 0x1b20ac: removes the files of folder whose name begins with prefix, but not keep (may be NULL): how many */
int delete_files_with_prefix(const char *folder, const char *prefix, const char *keep);

#ifdef __cplusplus
}
#endif

#endif
