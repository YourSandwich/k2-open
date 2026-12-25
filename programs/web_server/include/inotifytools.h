/* What web-server calls in libinotifytools (inotify-tools). The declarations are ours. GPLv3. */
#ifndef INOTIFYTOOLS_H
#define INOTIFYTOOLS_H

#include <sys/inotify.h>

#ifdef __cplusplus
extern "C" {
#endif

int inotifytools_initialize(void);
int inotifytools_error(void);
int inotifytools_watch_recursively(const char *path, int events);
int inotifytools_watch_file(const char *path, int events);
char *inotifytools_filename_from_wd(int wd);
struct inotify_event *inotifytools_next_event(int timeout);

#ifdef __cplusplus
}
#endif

#endif
