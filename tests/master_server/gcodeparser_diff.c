/* Replay of what master-server reads out of a gcode file: preloaded into stock under qemu-arm, this constructor hands
 * each file of $K2_GP_LIST to stock's functions and to ours (GcodeParser.c with its four parsers, GcodEmetadata.c,
 * base64.c) and compares the parser, the record of the print, both pictures, the log and the commands. Exits before main. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "FileManager.h"
#include "GcodEmetadata.h"
#include "GcodeParser.h"
#include "SaveFile.h"
#include "ShareState.h"
#include "logc.h"

#define TRACE 0x20000

typedef GcodeParser *(*ByFile)(char *fileName);
typedef int (*ReadFile)(char *path, PrintInfoJob *job);
typedef int (*SaveImage)(char *path, PrintInfoJob *job, int target);

typedef struct {
    const char *name;
    bool ready; /* klippy has told the limits */
    const char *model;
    int height;
    int nozzle; /* thousandths of a millimetre */
    unsigned int bedTemp;
    unsigned int extruderTemp;
    const char *pictures; /* the folder for the pictures, below the output folder */
} Printer;

static const Printer printers[] = {
    {"nothing known", false, "", 0, 0, 0, 0, "pictures"},
    {"K2 Plus", true, "F008", 350, 400, 120, 350, "pictures"},
    {"K2 0.6", true, "F021", 200, 600, 90, 280, "pictures"},
    {"unknown model, no folder", true, "F099", 100, 400, 60, 200, "missing"},
};

extern GcodeParser *gcodeParsers[4];
static GcodeParser **const stockParsers = (GcodeParser **)0x23f624;
static SystemConfig *const systemConfig = (SystemConfig *)0x23fb8c;
static UpdataPara *const updataPara = (UpdataPara *)0x23ff78;
static bool *const isReady = (bool *)0x246c38;

static char sentinel[] = "unset";
static char traces[2][TRACE];
static char *trace = traces[0];
static PrintInfoJob job, stockJob; /* one record for both sides: its address stands in the log */

static void note(const char *format, ...)
{
    size_t used = strlen(trace);
    va_list ap;

    va_start(ap, format);
    vsnprintf(trace + used, TRACE - used, format, ap);
    va_end(ap);
}

void logcImpl(int level, const char *location, const char *format, ...)
{
    char text[0x3000];
    va_list ap;

    va_start(ap, format);
    vsnprintf(text, sizeof(text), format, ap);
    va_end(ap);
    note("[%d %s] %s|", level, location, text);
}

/* Only the search for the slicer's name runs; copying a picture and making a folder are noted. */
FILE *popen(const char *cmd, const char *mode)
{
    static FILE *(*run)(const char *, const char *);

    if (run == NULL)
        *(void **)&run = dlsym(RTLD_NEXT, "popen");
    note("popen(%s)|", cmd);
    return run(strncmp(cmd, "grep ", 5) == 0 ? cmd : ":", mode);
}

static void noteParser(GcodeParser *parser, GcodeParser **table)
{
    int index = -1;
    int i;

    for (i = 0; i < 4; i++) {
        if (parser == table[i])
            index = i;
    }
    note("parser=%d%s names=", index, parser != NULL && index < 0 ? "(foreign)" : "");
    for (i = 0; i < 4; i++)
        note("%s,", table[i]->name != NULL ? table[i]->name : "(null)");
}

static void notePicture(const char *what, const char *path)
{
    unsigned int hash = 2166136261u;
    int size = 0;
    int byte;
    FILE *file = fopen(path, "r");

    if (file == NULL) {
        note("%s=none ", what);
        return;
    }
    for (; (byte = fgetc(file)) != EOF; size++)
        hash = (hash ^ (unsigned int)byte) * 16777619u;
    fclose(file);
    unlink(path);
    note("%s=%d:%08x ", what, size, hash);
}

static int verdict(const char *what, const char *path, const char *printer, const char *summary)
{
    bool same = strcmp(traces[0], traces[1]) == 0;

    if (strlen(traces[0]) >= TRACE - 1) {
        printf("ERROR trace full: %s\n", path);
        same = false;
    }
    printf("%s %s %s (%s) %s\n", same ? "OK" : "MISMATCH", what, strrchr(path, '/') + 1, printer, summary);
    if (!same)
        printf("  stock %s\n  ours  %s\n", traces[0], traces[1]);
    return same ? 0 : 1;
}

static int compareChoice(const char *what, ByFile stock, ByFile ours, char *path)
{
    int side, i;

    for (i = 0; i < 4; i++) {
        stockParsers[i]->name = sentinel;
        gcodeParsers[i]->name = sentinel;
    }
    for (side = 0; side < 2; side++) {
        trace = traces[side];
        trace[0] = '\0';
        noteParser((side == 0 ? stock : ours)(path), side == 0 ? stockParsers : gcodeParsers);
    }
    return verdict(what, path, "any", "");
}

static void setPrinter(const Printer *printer)
{
    *isReady = printer->ready;
    snprintf(systemConfig->modelStr, sizeof(systemConfig->modelStr), "%s", printer->model);
    systemConfig->bedHeight = printer->height;
    updataPara->nozzleDiameter = printer->nozzle;
    updataPara->bedMaxTemp = printer->bedTemp;
    updataPara->extruderMaxTemp = printer->extruderTemp;
}

static int compareRecord(char *path, const char *out, const Printer *printer, int target)
{
    static char summary[0x1000];
    int side;

    setPrinter(printer);
    for (side = 0; side < 2; side++) {
        trace = traces[side];
        trace[0] = '\0';
        memset(&job, 0, sizeof(job));
        snprintf(job.thumbnailPath, sizeof(job.thumbnailPath), "%s/%s/small.png", out, printer->pictures);
        snprintf(job.previewPath, sizeof(job.previewPath), "%s/%s/large.png", out, printer->pictures);
        note("read=%d|", (side == 0 ? (ReadFile)0xdd6a4 : GcodEmetadataReadFile)(path, &job));
        note("save=%d|", (side == 0 ? (SaveImage)0xdf4fc : GcodEmetadataSaveImage)(path, &job, target));
        notePicture("small", job.thumbnailPath);
        notePicture("large", job.previewPath);
        if (side == 0)
            memcpy(&stockJob, &job, sizeof(job));
    }
    if (memcmp(&stockJob, &job, sizeof(job)) != 0) {
        size_t at = 0;
        while (((unsigned char *)&stockJob)[at] == ((unsigned char *)&job)[at])
            at++;
        note("the records differ from +0x%x on", (unsigned int)at);
    }
    snprintf(summary, sizeof(summary),
             "%s: %d s, %.2f mm [%.2f %.2f %.2f], layer %.2f, size %.1f x %.1f x %.1f, %s, %s, temps %.0f/%.0f/%.0f, fits=%d, "
             "bytes %d-%d, %s",
             job.software, job.printTime, job.filamentLength, job.filamentLengths[0], job.filamentLengths[1],
             job.filamentLengths[2], job.layerHeightMm, job.modelSizeX, job.modelSizeY, job.modelHeightMm, job.material,
             job.multiColorMap, job.extruderTemp, job.bedTemp, job.chamberTemp, job.fileCheckResult, job.gcodeStartByte,
             job.gcodeEndByte, strstr(traces[1], "small="));
    return verdict("record", path, printer->name, summary);
}

__attribute__((constructor)) static void replayMain(void)
{
    const char *list = getenv("K2_GP_LIST");
    const char *out = getenv("K2_GP_OUT");
    char path[4096];
    int cases = 0, bad = 0;
    unsigned int i;
    FILE *fp;

    if (out == NULL || list == NULL || (fp = fopen(list, "r")) == NULL) {
        printf("ERROR no readable K2_GP_LIST, or no K2_GP_OUT\n");
        fflush(stdout);
        _exit(2);
    }
    /* FileManager.c's start fills these, and it does not run here. */
    strcpy(FileManagerGetDefaultFileIconPath(), "/default/icon.png");
    strcpy(FileManagerGetDefaultFilePreviewPath(), "/default/preview.png");
    strcpy(FileManagerGetDefaultFilePrintPhotoPath(), "/default/photo.png");
    while (fgets(path, sizeof(path), fp) != NULL) {
        path[strcspn(path, "\n")] = '\0';
        bad += compareChoice("byName", (ByFile)0x103d88, GcodeParserGetByName, path);
        bad += compareChoice("byGrep", (ByFile)0x103b84, GcodeParserGetByGrep, path);
        for (i = 0; i < sizeof(printers) / sizeof(printers[0]); i++)
            bad += compareRecord(path, out, &printers[i], i % 2);
        cases += 2 + i;
    }
    fclose(fp);
    printf("TOTAL %d MISMATCH %d\n", cases, bad);
    fflush(stdout);
    _exit(bad != 0);
}
