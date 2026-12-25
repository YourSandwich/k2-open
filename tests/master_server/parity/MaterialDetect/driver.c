/* Host replay driver for programs/master_server/Control/MaterialDetect.c: one call per stdin line; prints the part's log
 * lines as "<level> <file:line> <message>", each setSelected push, and the stubbed ShareState calls. Tests only. */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "MaterialDetect.h"
#include "ShareState.h"
#include "logc.h"
#include "multiColor.h"

void logcImpl(int level, const char *location, const char *format, ...)
{
    const char *base = strrchr(location, '/');
    va_list ap;

    printf("%d %s ", level, base ? base + 1 : location);
    va_start(ap, format);
    vprintf(format, ap);
    va_end(ap);
    putchar('\n');
}

void multicolor_add_point_task(const char *name, const void *data, size_t len)
{
    unsigned char first = 0;

    if (len > 0)
        memcpy(&first, data, 1);
    printf("1 multiColor.cpp:41 multicolor_add_point_task %s\n", name);
    printf("TASK %s %zu %u\n", name, len, first);
}

void ShareStateSetMaterialDetect(int detect)
{
    printf("SHARE detect %d\n", detect);
}

void ShareStateSetMaterialDetector(int value, unsigned int detector)
{
    printf("SHARE detector %d %u\n", value, detector);
}

static int run(const char *line)
{
    char cmd[32];
    int a, b;
    int n = sscanf(line, "%31s %d %d", cmd, &a, &b);

    if (n == 1 && strcmp(cmd, "Init") == 0)
        MaterialDetectInit();
    else if (n == 2 && strcmp(cmd, "SetBoxEnable") == 0)
        MaterialDetectSetBoxEnable(a != 0);
    else if (n == 2 && strcmp(cmd, "SetBoxStatus") == 0)
        MaterialDetectSetBoxStatus(a);
    else if (n == 3 && strcmp(cmd, "SetStatus") == 0)
        MaterialDetectSetStatus(a, b);
    else if (n == 1 && strcmp(cmd, "PrintStart") == 0)
        MaterialDetectPrintStart();
    else if (n == 1 && strcmp(cmd, "PrintEnd") == 0)
        MaterialDetectPrintEnd();
    else if (n == 1 && strcmp(cmd, "IsNeedTcmd") == 0)
        printf("RET %d\n", isNeedTcmd());
    else if (n == 1 && strcmp(cmd, "GetBoxEnable") == 0)
        printf("RET %d\n", MaterialDetectGetBoxEnable());
    else
        return -1;
    return 0;
}

int main(void)
{
    char line[128];
    unsigned lineno = 0;

    while (fgets(line, sizeof(line), stdin)) {
        lineno++;
        if (!strchr(line, '\n') && !feof(stdin)) {
            fprintf(stderr, "driver: line %u longer than %zu bytes\n", lineno, sizeof(line) - 2);
            return 2;
        }
        if (run(line) != 0) {
            fprintf(stderr, "driver: line %u: unknown call: %s", lineno, line);
            return 2;
        }
    }
    return ferror(stdin) ? 2 : 0;
}
