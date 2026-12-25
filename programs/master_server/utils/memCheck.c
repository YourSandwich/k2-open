/* A watch on the program's own memory: a thread logs it, and ends the program when it takes too much. GPLv3. */
#include "memCheck.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "logc.h"

/* pthread.h has it for _GNU_SOURCE only, which would bring another fscanf than stock's. */
int pthread_setname_np(pthread_t thread, const char *name);

static int limitKb = 1024;
static int seconds = 1;
static void (*exceeded)(void);

/* 0x1aea04: the memory in use, -1 when it cannot be read */
long MemCheckReadKb(void)
{
    long pages = 0;
    char path[32];
    FILE *file;

    snprintf(path, sizeof(path), "/proc/%d/statm", getpid());
    file = fopen(path, "r");
    if (file == NULL)
        return -1;
    if (fscanf(file, "%*s %ld", &pages) == 1) {
        fclose(file);
        return pages * sysconf(_SC_PAGESIZE) / 1024;
    }
    fclose(file);
    return -1;
}

static void *Watch(__attribute__((unused)) void *arg)
{
    pthread_setname_np(pthread_self(), "memCheck");
    while (1) {
        long used = MemCheckReadKb();

        logcImpl(1, "utils/memCheck.c:38", "memery usage: %ld KB\n", used);
        if (used > limitKb) {
            logcImpl(3, "utils/memCheck.c:41", "内存占用超过阈值: %ld KB\n", used);
            if (exceeded != NULL)
                exceeded();
            exit(1);
        }
        sleep(seconds);
    }
    return NULL;
}

void MemCheckStart(int everySeconds, int limit, void (*callback)(void))
{
    pthread_t thread;

    limitKb = limit;
    seconds = everySeconds;
    exceeded = callback;
    pthread_create(&thread, NULL, Watch, NULL);
    pthread_detach(thread);
}
