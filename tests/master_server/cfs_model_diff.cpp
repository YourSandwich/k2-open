/* Material model replay: preloaded into stock master-server under qemu-arm, this constructor drives one side
 * (K2_CFS_SIDE stock: stock's boxList by its entries; ours: programs/master_server/Control/MultiColor) through one corpus file
 * of cfs_model_corpus.py, writes a trace (log lines, publishes, recorded downstream calls) and exits before main. */
#include <fcntl.h>
#include <json-c/json.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <ucontext.h>
#include <unistd.h>

#include <string>

#include "FileManager.h"
#include "MaterialDetect.h"
#include "boxList.hpp"
#include "colorMatch.hpp"
#include "open_contracts.hpp"

static FILE *trace;
static int epdBox = -1;

static void fail(const char *what)
{
    fprintf(stderr, "ERROR %s\n", what);
    _exit(2);
}

extern "C" void logcImpl(int level, const char *location, const char *format, ...)
{
    va_list ap;
    va_start(ap, format);
    char *text = NULL;
    int n = vasprintf(&text, format, ap);
    va_end(ap);
    if (n < 0)
        fail("vasprintf");
    while (n > 0 && text[n - 1] == '\n')
        text[--n] = '\0';
    fprintf(trace, "LOG %d %s %s\n", level, location, text);
    free(text);
}

static void crashed(int sig, siginfo_t *info, void *context)
{
    const mcontext_t &m = ((ucontext_t *)context)->uc_mcontext;
    char line[128];
    int n = snprintf(line, sizeof(line), "ERROR signal %d at pc %#lx lr %#lx address %p\n", sig, m.arm_pc, m.arm_lr,
                     info->si_addr);
    if (n > 0 && write(2, line, (size_t)n < sizeof(line) ? (size_t)n : sizeof(line) - 1) < 0)
        _exit(4);
    int maps = open("/proc/self/maps", O_RDONLY);
    char buf[4096];
    ssize_t got;
    while (maps >= 0 && (got = read(maps, buf, sizeof(buf))) > 0)
        if (write(2, buf, (size_t)got) < 0)
            _exit(4);
    _exit(3);
}

static void hex(const char *tag, const void *data, size_t len)
{
    fprintf(trace, " %s=", tag);
    for (size_t i = 0; data != NULL && i < len; i++)
        fprintf(trace, "%02x", ((const unsigned char *)data)[i]);
}

static const char *text(const char *s)
{
    return s != NULL ? s : "(null)";
}

static int recRequest(const char *method, json_object *params, int replyType, int origin)
{
    fprintf(trace, "CALL PrintControl request %s %s %d %d\n", text(method), json_object_to_json_string(params),
            replyType, origin);
    json_object_put(params);
    return 0;
}

static void recBoxInfoSet(unsigned char box, const char *sn, const char *fw, const char *type, const char *uuid)
{
    fprintf(trace, "CALL cfs_box_info_set %u %s %s %s %s\n", box, text(sn), text(fw), text(type), text(uuid));
}

static void recBoxStatusChanged(unsigned char box, const char *prev, const char *status, const char *sn,
                                const char *fw, const char *type, const char *uuid)
{
    fprintf(trace, "CALL cfs_box_status_changed %u %s %s %s %s %s %s\n", box, text(prev), text(status), text(sn),
            text(fw), text(type), text(uuid));
}

static void recSlotChanged(unsigned char box, int slot, BoxSlotInfo *before, BoxSlotInfo *after)
{
    fprintf(trace, "CALL cfs_slot_changed %u %d", box, slot);
    hex("before", before, sizeof(BoxSlotInfo));
    hex("after", after, sizeof(BoxSlotInfo));
    fputc('\n', trace);
}

static void recDryingReport(unsigned char box, int *report)
{
    fprintf(trace, "CALL cfs_drying_report %u", box);
    hex("report", report, 12 * sizeof(int));
    fputc('\n', trace);
}

static void recSlotsReportAll(void)
{
    fprintf(trace, "CALL cfs_slots_report_all\n");
}

static void recSetMileage(int box, double v)
{
    fprintf(trace, "CALL EmptyPrintDetectSetMileage %d %.17g\n", box, v);
}

static void recSetBox(int box)
{
    epdBox = box;
    fprintf(trace, "CALL EmptyPrintDetectSetBoxId %d\n", box);
}

static int recGetBox(void)
{
    fprintf(trace, "CALL EmptyPrintDetectGetBoxId -> %d\n", epdBox);
    return epdBox;
}

static void recSetUseup(char useup)
{
    fprintf(trace, "CALL EmptyPrintDetectSetUseUp %d\n", useup);
}

static void recPointTask(const char *name, const void *data, size_t len)
{
    fprintf(trace, "CALL multicolor_add_point_task %s", text(name));
    hex("data", data, len);
    fputc('\n', trace);
}

/* Each stock entry below is overwritten with "ldr pc, [pc, #-4]; .word recorder", so stock's own direct calls land in
 * the recorder with their arguments untouched. */
static void patch(uintptr_t entry, void (*target)())
{
    uintptr_t page = entry & ~(uintptr_t)0xfff;
    if (mprotect((void *)page, 0x2000, PROT_READ | PROT_WRITE | PROT_EXEC) != 0)
        fail("mprotect");
    uint32_t *p = (uint32_t *)entry;
    p[0] = 0xe51ff004;
    p[1] = (uint32_t)(uintptr_t)target;
    __builtin___clear_cache((char *)p, (char *)(p + 2));
}

void saveModifyFile(const std::string &boxID, const std::string &materialID, filament &f)
{
    ((void (*)(const std::string &, const std::string &, filament &))0x180ca8)(boxID, materialID, f);
}

json_object *readModifyFile(void)
{
    return ((json_object * (*)(void))0x181c00)();
}

colorMatch *colorMatch::instance;

void colorMatch::add(std::string key, const std::string &color, const std::string &type, bool fromFile)
{
    ((void (*)(colorMatch *, std::string, const std::string &, const std::string &, bool))0x18cc2c)(this, key, color,
                                                                                                   type, fromFile);
}

bool colorMatch::remove(std::string key)
{
    return ((bool (*)(colorMatch *, std::string))0x18cff4)(this, key);
}

bool colorMatch::removeBox(const std::string &boxName)
{
    return ((bool (*)(colorMatch *, const std::string &))0x18d0b8)(this, boxName);
}

void colorMatch::setDirty()
{
    ((void (*)(colorMatch *))0x18ddfc)(this);
}

extern "C" {
char *FileManagerGetMaterialDatabasePath(void)
{
    return ((char *(*)(void))0x1a5098)();
}

void cfs_box_info_set(unsigned char box, const char *sn, const char *fw_version, const char *type, const char *uuid)
{
    recBoxInfoSet(box, sn, fw_version, type, uuid);
}

void cfs_box_status_changed(unsigned char box, const char *prev_status, const char *status, const char *sn,
                            const char *fw_version, const char *type, const char *uuid)
{
    recBoxStatusChanged(box, prev_status, status, sn, fw_version, type, uuid);
}

void cfs_slots_report_all(void)
{
    recSlotsReportAll();
}

void cfs_drying_report(unsigned char box, int *report)
{
    recDryingReport(box, report);
}

void cfs_slot_changed(unsigned char box, int slot, BoxSlotInfo *before, BoxSlotInfo *after)
{
    recSlotChanged(box, slot, before, after);
}

void EmptyPrintDetectSetMileage(int box, double v)
{
    recSetMileage(box, v);
}

void EmptyPrintDetectSetBoxId(int box)
{
    recSetBox(box);
}

int EmptyPrintDetectGetBoxId(void)
{
    return recGetBox();
}

void EmptyPrintDetectSetUseUp(char useup)
{
    recSetUseup(useup);
}

int PrintControlQueueRequest(char *method, json_object *params, unsigned int replyType, int origin)
{
    return recRequest(method, params, replyType, origin);
}

PrintInfo *ShareStateGetPrintInfo(void)
{
    return ((PrintInfo * (*)(void))0x403b8)();
}

void MaterialDetectSetBoxStatus(int status)
{
    ((void (*)(int))0x9e85c)(status);
}

void MaterialDetectSetBoxEnable(bool enable)
{
    ((void (*)(bool))0x9e7e0)(enable);
}
}

struct side {
    void (*load)(void *);
    void (*parse)(void *, json_object *);
    void (*parseRack)(void *, json_object *);
    json_object *(*toJson)(void *);
    void (*getRackInfo)(void *);
    void (*updateTnnMap)(void *);
    bool (*setSelected)(void *, bool);
};

static void publish(const side &s, void *list)
{
    json_object *obj = s.toJson(list);
    fprintf(trace, "PUBLISH %s\n", obj != NULL ? json_object_to_json_string(obj) : "(null)");
    json_object_put(obj);
}

static void run(const side &s, void *list, json_object *corpus)
{
    s.load(list);
    json_object *tasks = json_object_object_get(corpus, "tasks");
    size_t count = json_object_array_length(tasks);
    for (size_t i = 0; i < count; i++) {
        json_object *task = json_object_array_get_idx(tasks, i);
        const char *op = json_object_get_string(json_object_object_get(task, "op"));
        json_object *arg = json_object_object_get(task, "json");
        fprintf(trace, "TASK %zu %s\n", i, text(op));
        if (op == NULL)
            fail("task without op");
        json_object *filter = json_object_object_get(task, "filter");
        if (filter != NULL) {
            const char *names = json_object_get_string(filter);
            if (names == NULL || strlen(names) >= 0x100)
                fail("filter missing or too long");
            strcpy((char *)ShareStateGetPrintInfo() + 0x3644, names);
        }
        if (strcmp(op, "box") == 0) {
            s.parse(list, arg);
            publish(s, list);
        } else if (strcmp(op, "rack") == 0) {
            s.parseRack(list, arg);
            publish(s, list);
        } else if (strcmp(op, "updateTnnMap") == 0) {
            s.updateTnnMap(list);
            publish(s, list);
        } else if (strcmp(op, "getRackInfo") == 0) {
            s.getRackInfo(list);
        } else if (strcmp(op, "setSelected") == 0) {
            if (s.setSelected(list, json_object_get_int(json_object_object_get(task, "value")) != 0))
                publish(s, list);
        } else {
            fail("unknown op");
        }
    }
}

__attribute__((constructor)) static void replayMain(void)
{
    const char *sideName = getenv("K2_CFS_SIDE"), *corpusPath = getenv("K2_CFS_CORPUS");
    const char *tracePath = getenv("K2_CFS_TRACE"), *dir = getenv("K2_CFS_DIR"), *db = getenv("K2_CFS_DB");
    if (sideName == NULL || corpusPath == NULL || tracePath == NULL || dir == NULL || db == NULL)
        fail("K2_CFS_SIDE, _CORPUS, _TRACE, _DIR and _DB are required");
    struct sigaction sa = {};
    sa.sa_sigaction = crashed;
    sa.sa_flags = SA_SIGINFO;
    for (int sig : {SIGSEGV, SIGBUS, SIGILL, SIGABRT})
        if (sigaction(sig, &sa, NULL) != 0)
            fail("sigaction");
    trace = fopen(tracePath, "w");
    json_object *corpus = json_object_from_file(corpusPath);
    if (trace == NULL || corpus == NULL || json_object_get_int(json_object_object_get(corpus, "version")) != 1)
        fail("trace not writable, or corpus unreadable or not version 1");
    if (setvbuf(trace, NULL, _IOLBF, 0) != 0)
        fail("setvbuf");
    patch(0xa9e0c, (void (*)())recRequest);
    patch(0x44450, (void (*)())recBoxInfoSet);
    patch(0x44544, (void (*)())recBoxStatusChanged);
    patch(0x44a50, (void (*)())recSlotChanged);
    patch(0x47924, (void (*)())recDryingReport);
    patch(0x44bb0, (void (*)())recSlotsReportAll);
    patch(0xab7c4, (void (*)())recSetMileage);
    patch(0xab8a8, (void (*)())recSetBox);
    patch(0xab9b8, (void (*)())recGetBox);
    patch(0xab93c, (void (*)())recSetUseup);
    patch(0x1a0120, (void (*)())recPointTask);
    if (snprintf((char *)0x45cc38, 0x200, "%s/material_modify_info.json", dir) >= 0x200 ||
        snprintf((char *)0x45ce38, 0x200, "%s", db) >= 0x200)
        fail("path too long");
    ((char *)ShareStateGetPrintInfo())[0x3644] = '\0';
    json_object *modify = json_object_object_get(corpus, "modify");
    if (modify != NULL && json_object_to_file((char *)0x45cc38, modify) != 0)
        fail("modify file not written");
    // Locals, not namespace-scope tables: this constructor runs before the file's own dynamic initialisers.
    const side stockSide = {
        (void (*)(void *))0x19c798, (void (*)(void *, json_object *))0x19b7a8,
        (void (*)(void *, json_object *))0x19bca4, (json_object * (*)(void *))0x19bce8, (void (*)(void *))0x19cb54,
        (void (*)(void *))0x19cea8, (bool (*)(void *, bool))0x19cf7c,
    };
    const side oursSide = {
        [](void *b) { ((boxList *)b)->loadModifyFile(); },
        [](void *b, json_object *o) { ((boxList *)b)->parse(o); },
        [](void *b, json_object *o) { ((boxList *)b)->parseRack(o); },
        [](void *b) { return ((boxList *)b)->toJson(); },
        [](void *b) { ((boxList *)b)->getRackInfo(); },
        [](void *b) { ((boxList *)b)->updateTnnMap(); },
        [](void *b, bool v) { return ((boxList *)b)->setSelected(v); },
    };
    if (strcmp(sideName, "stock") == 0) {
        void *list = aligned_alloc(8, sizeof(boxList));
        if (list == NULL)
            fail("alloc");
        ((void (*)(void *))0x19b32c)(list);
        run(stockSide, list, corpus);
    } else if (strcmp(sideName, "ours") == 0) {
        run(oursSide, new boxList(), corpus);
    } else {
        fail("K2_CFS_SIDE is stock or ours");
    }
    fflush(trace);
    _exit(0);
}
