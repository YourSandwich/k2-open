/* The logger of stock 1.1.8.0's libCrLog.so: a file <name>.log that is packed when it is full, the older ones numbered. The names of
   its own functions are in its texts, but for the two threads'; those and the file's name were chosen here. GPLv3. */
#include "CrLog.h"

#include <dirent.h>
#include <fcntl.h>
#include <stdlib.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include <json-c/json.h>

#define SYNC_SECONDS 60

#define TELL(level, line, ...) \
    do { \
        if (GetLogLevel() <= CRLOG_##level) { \
            printf("[" #level "] "); \
            printf("%s %d : ", __func__, line); \
            printf(__VA_ARGS__); \
            printf("\n"); \
        } \
    } while (0)

static struct {
    int level;
    int locked;
} state = {CRLOG_WARNING, 1};
static struct {
    int level;
    char folder[80];
    char file[200];
    char name[20];
    int route; /* 1 the file, 0 the terminal */
} config = {.level = CRLOG_WARNING, .folder = "./", .name = "FileLog", .route = 1};
static int file_number = 3;
static unsigned long long file_size = 1024 * 1024;
static int log_fd = -1;
static bool async_started;
static bool async_log;
static struct timeval last_sync;
static pthread_mutex_t log_mutex;
pthread_mutex_t asyncLogMutex = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t asyncLogCondition = PTHREAD_COND_INITIALIZER;
static char async_text[4096];

static int DetectSystemResult(int status);
static int LogFileOperation(const char *text, int length, struct timeval now);
static void CompressLogFiles(const char *file);
static void DeleteLogFiles(void);
static void *RollThread(void *unused);
static void *AsyncLogThread(void *unused);

void SetLogLevel(int level)
{
    state.level = level;
}

int GetLogLevel(void)
{
    return state.level;
}

void SetLogFileNum(int number)
{
    file_number = number;
}

int GetLogFileNum(void)
{
    return file_number;
}

void SetSingleLogFileSize(int megabytes)
{
    file_size = megabytes * 1024 * 1024;
}

int GetSingleLogFileSize(void)
{
    return file_size / 1024 / 1024;
}

void SetAsyncLog(bool on)
{
    if (on && !async_started) {
        pthread_t thread;

        pthread_create(&thread, NULL, AsyncLogThread, NULL);
        async_started = true;
    }
    async_log = on;
}

bool IsAsyncLog(void)
{
    return async_log;
}

int CrLogOpen(const char *folder, const char *name)
{
    CrPthreadMutexInit(&log_mutex, NULL);
    if (folder) {
        memset(config.folder, 0, sizeof(config.folder));
        size_t length = strlen(folder);
        strncpy(config.folder, folder, length < sizeof(config.folder) - 1 ? length : sizeof(config.folder) - 1);
    }
    if (name) {
        memset(config.name, 0, sizeof(config.name));
        size_t length = strlen(name);
        strncpy(config.name, name, length < sizeof(config.name) - 1 ? length : sizeof(config.name) - 1);
    }
    TELL(INFO, 138, "now,the log file name is %s.", config.name);
    if (!CrLogRecreate())
        return -1;
    return 0;
}

int CrLogRecreate(void)
{
    int level, route;

    if (access(config.folder, F_OK) != 0) {
        char command[256] = "mkdir -p ";

        strcat(command, config.folder);
        if (DetectSystemResult(system(command)) != 0)
            TELL(WARNING, 157, "create dir fail; cmd = %s!!!", command);
    }
    char settings[256] = {0};
    strcat(settings, config.folder);
    strcat(settings, "/log_config.json");
    if (access(settings, F_OK) != 0) {
        char command[256] = "touch ";
        json_object *json;

        strcat(command, settings);
        if (DetectSystemResult(system(command)) != 0)
            TELL(WARNING, 172, "create log config fail; cmd = %s!!!", command);
        level = CRLOG_DEBUG;
        route = 1;
        json = json_object_new_object();
        json_object_object_add(json, "#log_level", json_object_new_string("LOG_DEFAULT=0, LOG_DEBUG=1, LOG_INFO=2, LOG_WARNING=3, LOG_ERROR=4"));
        json_object_object_add(json, "log_level", json_object_new_int(level));
        json_object_object_add(json, "#log_route", json_object_new_string("file=1, console=0"));
        json_object_object_add(json, "log_route", json_object_new_int(route));
        json_object_to_file_ext(settings, json, JSON_C_TO_STRING_PRETTY);
        json_object_put(json);
    } else {
        json_object *json = json_object_from_file(settings);

        if (!json) {
            TELL(WARNING, 188, "json failed\n");
            return 0;
        }
        level = json_object_get_int(json_object_object_get(json, "log_level"));
        route = json_object_get_int(json_object_object_get(json, "log_route"));
        json_object_put(json);
    }
    TELL(INFO, 198, "Log config; level = %d, route = %d", level, route);
    if (level < CRLOG_DEFAULT || level > CRLOG_ERROR)
        TELL(WARNING, 202, "the log level (%d) is error!", level);
    config.route = route;
    config.level = level;
    SetLogLevel(level);
    if (!config.route)
        return 1;
    char file[200] = {0};
    char name[25] = {0};
    char path[105] = {0};
    int fd;

    strcpy(path, config.folder);
    sprintf(name, "%s.log", config.name);
    strcat(path, name);
    strcpy(file, path);
    fd = open(file, O_RDWR | O_CREAT, 0644);
    if (fd < 0) {
        close(fd);
        return 0;
    }
    lseek(fd, 0, SEEK_END);
    log_fd = fd;
    memset(config.file, 0, sizeof(config.file));
    strcpy(config.file, file);
    TELL(INFO, 229, "File file name : %s and fd : %d", config.file, log_fd);
    return 1;
}

int CrLogWrite(int level, const char *text, int length)
{
    struct timeval now;
    struct tm *local;

    (void)level;
    if (!text)
        return 0;
    char line[2048] = {0};
    gettimeofday(&now, NULL);
    local = localtime(&now.tv_sec);
    snprintf(line, sizeof(line), "[%d/%02d/%02d-%02d:%02d:%02d:%06ld]-%s\n", local->tm_year + 1900, local->tm_mon + 1, local->tm_mday,
             local->tm_hour, local->tm_min, local->tm_sec, now.tv_usec, text);
    if (async_log) {
        pthread_mutex_lock(&asyncLogMutex);
        strcat(async_text, line);
        pthread_cond_signal(&asyncLogCondition);
        pthread_mutex_unlock(&asyncLogMutex);
    } else {
        LogFileOperation(line, strlen(line), now);
    }
    return length;
}

int CrLogClose(void)
{
    close(log_fd);
    CrPthreadMutexDestroy(&log_mutex);
    return 0;
}

int CrLogLock(void)
{
    if (state.locked)
        return CrPthreadMutexLock(&log_mutex);
    return 1;
}

int CrLogUnLock(void)
{
    if (state.locked)
        return CrPthreadMutexUnLock(&log_mutex);
    return 1;
}

static void *AsyncLogThread(void *unused)
{
    (void)unused;
    while (1) {
        struct timeval now;

        pthread_mutex_lock(&asyncLogMutex);
        pthread_cond_wait(&asyncLogCondition, &asyncLogMutex);
        gettimeofday(&now, NULL);
        LogFileOperation(async_text, sizeof(async_text), now);
        memset(async_text, 0, sizeof(async_text));
        pthread_mutex_unlock(&asyncLogMutex);
    }
    return NULL;
}

static void CompressLogFiles(const char *file)
{
    char name[100] = {0};
    char from[4096] = {0};
    char to[4096] = {0};
    int n;

    for (n = file_number; n-- > 0;) {
        if (n + 1 == file_number)
            continue;
        if (n == 0) {
            char command[512] = {0};

            snprintf(command, sizeof(command), "gzip %s.0", file);
            if (DetectSystemResult(system(command)) == 0)
                TELL(INFO, 433, "CompressLogFiles = %s.0 successfully.!", file);
            else
                TELL(WARNING, 435, "Failed to compress log file; file = %s.0!!!", file);
        }
        memset(name, 0, sizeof(name));
        snprintf(name, sizeof(name), "%s.log.%d.gz", config.name, n);
        memset(from, 0, sizeof(from));
        strcpy(from, config.folder);
        strcat(from, name);
        memset(name, 0, sizeof(name));
        snprintf(name, sizeof(name), "%s.log.%d.gz", config.name, n + 1);
        memset(to, 0, sizeof(to));
        strcpy(to, config.folder);
        strcat(to, name);
        if (access(from, F_OK) == 0)
            rename(from, to);
    }
    sync();
}

static void DeleteLogFiles(void)
{
    char command[4096] = {0};
    struct dirent *entry;
    DIR *folder;

    snprintf(command, sizeof(command), "rm -rf %s*_logfile.txt && sync", config.folder);
    system(command);
    memset(command, 0, sizeof(command));
    snprintf(command, sizeof(command), "rm -rf %s*.tar.gz && sync", config.folder);
    system(command);
    folder = opendir(config.folder);
    if (folder) {
        while ((entry = readdir(folder)) != NULL) {
            int number;

            if (entry->d_type != DT_REG || !strstr(entry->d_name, config.name) || !strstr(entry->d_name, ".gz"))
                continue;
            sscanf(entry->d_name, "%*[^0-9]%d", &number);
            if (number >= file_number) {
                char file[4096] = {0};

                snprintf(file, sizeof(file), "%s/%s", config.folder, entry->d_name);
                TELL(INFO, 493, "remove found file: %s", file);
                remove(file);
            }
        }
        closedir(folder);
    }
    sync();
}

static void *RollThread(void *unused)
{
    (void)unused;
    CompressLogFiles(config.file);
    DeleteLogFiles();
    pthread_detach(pthread_self());
}

static int LogFileOperation(const char *text, int length, struct timeval now)
{
    if (config.route && log_fd >= 0) {
        if (write(log_fd, text, length) < 0 || access(config.file, F_OK) != 0) {
            CrLogRecreate();
        } else if ((int)file_size <= lseek(log_fd, 0, SEEK_END)) {
            pthread_t thread;
            int fd;

            fsync(log_fd);
            close(log_fd);
            char full[4096] = {0};
            strcpy(full, config.file);
            strcat(full, ".0");
            rename(config.file, full);
            fd = open(config.file, O_RDWR | O_CREAT, 0644);
            if (fd < 0) {
                close(fd);
                return 0;
            }
            log_fd = fd;
            if (pthread_create(&thread, NULL, RollThread, NULL) != 0)
                TELL(ERROR, 520, "create log pthread error!");
        }
        if (now.tv_sec > last_sync.tv_sec + SYNC_SECONDS) {
            fsync(log_fd);
            last_sync = now;
        }
    } else {
        printf("%s", text);
    }
}

static int DetectSystemResult(int status)
{
    if (status == -1) {
        TELL(ERROR, 528, "system: system error!");
        return -1;
    }
    if (WIFEXITED(status)) {
        if (WEXITSTATUS(status) == 0)
            return 0;
        TELL(ERROR, 540, "system: run shell script fail, script exit code: %d\n", WEXITSTATUS(status));
        return -1;
    }
    TELL(ERROR, 545, "system: exit status = [%d]\n", WEXITSTATUS(status));
    return -1;
}
