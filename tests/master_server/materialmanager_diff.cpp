/* materialManager.cpp replay: preloaded into stock master-server under qemu-arm, this constructor runs stock's
 * materialManager.cpp and multiColor.cpp functions and ours on the same inputs (recorded box and rack pushes,
 * scripted edit files and tasks), with calls into the material model and colorMatch.cpp forwarded to stock, and
 * compares logs, file writes, shared memory, notices and state. */
#include <dlfcn.h>
#include <sched.h>
#include <time.h>
#include <json-c/json.h>
#include <semaphore.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include <fstream>
#include <map>
#include <string>
#include <vector>

#include "Controller.h"
#include "FileManager.h"
#include "JsonSet.hpp"
#include "Main.h"
#include "binMaterial.hpp"
#include "colorMatch.hpp"
#include "materialManager.hpp"
#include "modifyFile.hpp"
#include "multiColor.h"
#include "open_contracts.hpp"

#define STOCK(addr, type) ((type)(addr))

extern materialManager multicolorManager;

static void *const stockManager = (void *)0x4586a8;
static std::string &trace()
{
    static std::string text;
    return text;
}

static pthread_mutex_t traceLock = PTHREAD_MUTEX_INITIALIZER;
static const char *modifyFileText;
static sem_t published;
static int total, mismatches;

static void record(std::string line)
{
    for (size_t i = line.find('\n'); i != std::string::npos; i = line.find('\n', i)) {
        line.replace(i, 1, "\\n");
    }
    pthread_mutex_lock(&traceLock);
    trace() += line + "\n";
    pthread_mutex_unlock(&traceLock);
}

static std::string take()
{
    pthread_mutex_lock(&traceLock);
    std::string out = trace();
    trace().clear();
    pthread_mutex_unlock(&traceLock);
    return out;
}

extern "C" void logcImpl(int level, const char *location, const char *format, ...)
{
    char text[8192];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    record("log " + std::to_string(level) + " " + location + " " + text);
}

extern "C" int json_object_to_file_ext(const char *path, struct json_object *obj, int flags)
{
    record(std::string("file ") + path + " " + std::to_string(flags) + " " + json_object_to_json_string_ext(obj, flags));
    return 0;
}

extern "C" struct json_object *json_object_from_file(const char *path)
{
    record(std::string("read ") + path);
    return modifyFileText == nullptr ? nullptr : json_tokener_parse(modifyFileText);
}

static int post(const char *who, void *msg, size_t size)
{
    std::string bytes;
    for (size_t i = 0; i < size; i++) {
        char hex[4];
        snprintf(hex, sizeof(hex), "%02x", ((unsigned char *)msg)[i]);
        bytes += hex;
    }
    record(std::string("post ") + who + " " + bytes);
    if (strcmp(who, "display") == 0) {
        sem_post(&published);
    }
    return 0;
}

static int postApp(void *msg, size_t size) { return post("app", msg, size); }
static int postWeb(void *msg, size_t size) { return post("web", msg, size); }
static int postDisplay(void *msg, size_t size) { return post("display", msg, size); }

static ManagerHandle appHandle = {0, postApp}, webHandle = {0, postWeb}, displayHandle = {0, postDisplay};
ManagerHandle *mainAppHandle, *mainWebHandle, *mainDisplayHandle;

char *FileManagerGetMaterialBoxInfoPath(void) { return STOCK(0x1a5074, char *(*)(void))(); }
char *FileManagerGetMaterialModifyInfoPath(void) { return STOCK(0x1a5080, char *(*)(void))(); }
int ControllerWriteMaterialShm(const char *text, size_t len) { return STOCK(0xee790, int (*)(const char *, size_t))(text, len); }

boxList::boxList() { STOCK(0x19b32c, void (*)(boxList *))(this); }
boxList::~boxList() { STOCK(0x19b434, void (*)(boxList *))(this); }
void boxList::parse(json_object *box) { STOCK(0x19b7a8, void (*)(boxList *, json_object *))(this, box); }
void boxList::parseRack(json_object *rack) { STOCK(0x19bca4, void (*)(boxList *, json_object *))(this, rack); }
json_object *boxList::toJson() { return STOCK(0x19bce8, json_object *(*)(boxList *))(this); }
void boxList::modify(json_object *param) { STOCK(0x19c278, void (*)(boxList *, json_object *))(this, param); }
void boxList::loadModifyFile() { STOCK(0x19c798, void (*)(boxList *))(this); }
void boxList::getRackInfo() { STOCK(0x19cb54, void (*)(boxList *))(this); }
void boxList::updateTnnMap() { STOCK(0x19cea8, void (*)(boxList *))(this); }
bool boxList::setSelected(bool selected) { return STOCK(0x19cf7c, bool (*)(boxList *, bool))(this, selected); }
bool boxList::getSlotInfo(unsigned char box, int slot, BoxSlotInfo *info)
{
    return STOCK(0x19cfd8, bool (*)(boxList *, unsigned char, int, BoxSlotInfo *))(this, box, slot, info);
}
binMaterialMap *binMaterialMap::getInstance() { return STOCK(0x1989f4, binMaterialMap *(*)(void))(); }
void binMaterialMap::set(const std::string &box, const binMaterial &material)
{
    STOCK(0x188aa0, void (*)(binMaterialMap *, const std::string &, const binMaterial &))(this, box, material);
}
colorMatch *colorMatch::getInstance() { return STOCK(0x1987f8, colorMatch *(*)(void))(); }
void colorMatch::request(const char *path, int *count)
{
    STOCK(0x18e60c, void (*)(colorMatch *, const char *, int *))(this, path, count);
}
filament::filament() { STOCK(0x1a215c, void (*)(filament *))(this); }

static unsigned char *shm;

static std::string shmText()
{
    size_t len = strnlen((const char *)shm, 0x100000);
    for (size_t i = len; i < 0x100000; i++) {
        if (shm[i] != 0) {
            return "shm not zero-padded at " + std::to_string(i);
        }
    }
    return "shm " + std::string((const char *)shm, len);
}

static std::string state(const void *manager, bool withNotified = true)
{
    const unsigned char *bytes = (const unsigned char *)manager;
    unsigned int seconds;
    memcpy(&seconds, bytes + 0x50, sizeof(seconds));
    return "state wait=" + std::to_string(seconds) +
           (withNotified ? " notified=" + std::to_string(bytes[0x54]) : std::string()) +
           " running=" + std::to_string(bytes[0x55]);
}

static const char boxPath[] = "/material_box_info.json", modifyPath[] = "/material_modify_info.json";

static bool p1Output(const std::string &line)
{
    if (line.compare(0, 4, "log ") == 0) {
        /* The material model's rack parse line prints only the json materialManager.cpp's rack task passes: the one
         * trace of that task */
        return line.find("Control/MultiColor/materialManager.cpp") != std::string::npos ||
               line.find("Control/MultiColor/multiColor.cpp") != std::string::npos ||
               line.find("Control/MultiColor/rackMaterial.cpp:7 ") != std::string::npos;
    }
    if (line.compare(0, 5, "post ") == 0) {
        return line.find(" 01000000140000003a21") != std::string::npos;
    }
    if (line.compare(0, 5, "file ") == 0 || line.compare(0, 5, "read ") == 0) {
        return line.compare(5, sizeof(boxPath) - 1, boxPath) == 0 ||
               line.compare(5, sizeof(modifyPath) - 1, modifyPath) == 0;
    }
    return true;
}

static std::string filtered(const std::string &trace)
{
    std::string out, line;
    for (size_t start = 0, end; start < trace.size(); start = end + 1) {
        end = trace.find('\n', start);
        line = trace.substr(start, end - start);
        if (p1Output(line)) {
            out += line + "\n";
        }
    }
    return out;
}

static void compare(const std::string &name, const std::string &stock, const std::string &ours)
{
    total++;
    if (stock != ours) {
        mismatches++;
        printf("MISMATCH %s\n--- stock\n%s--- ours\n%s", name.c_str(), stock.c_str(), ours.c_str());
    }
}

static void redirect(unsigned int entry, void *target)
{
    mprotect((void *)(entry & ~0xfffu), 0x2000, PROT_READ | PROT_WRITE | PROT_EXEC);
    unsigned int *code = (unsigned int *)entry;
    code[0] = 0xe51ff004;
    code[1] = (unsigned int)target;
    __builtin___clear_cache((char *)code, (char *)(code + 2));
}

static void onBoth(const std::string &name, void (*stockSide)(void *), void (*ourSide)(void *), void *arg)
{
    fprintf(stderr, "scenario %s\n", name.c_str());
    take();
    fprintf(stderr, " stock side\n");
    stockSide(arg);
    std::string stock = filtered(take()) + shmText() + "\n";
    memset(shm, 0, 0x100000);
    fprintf(stderr, " our side\n");
    /* Stock's box model, which both sides run, queues setSelected through this entry: on our side it is our queue's */
    unsigned int *addPointTask = (unsigned int *)0x1a0120;
    const unsigned int entry[2] = {addPointTask[0], addPointTask[1]};
    redirect(0x1a0120, (void *)multicolor_add_point_task);
    ourSide(arg);
    memcpy(addPointTask, entry, sizeof(entry));
    __builtin___clear_cache((char *)addPointTask, (char *)(addPointTask + 2));
    std::string ours = filtered(take()) + shmText() + "\n";
    memset(shm, 0, 0x100000);
    compare(name, stock, ours);
    if (getenv("K2_P1_DUMP") != nullptr) {
        fprintf(stderr, "DUMP %s\n%sEND\n", name.c_str(), stock.c_str());
    }
}

struct pushArg {
    const char *task;
    std::string json;
};

static void stockPush(void *arg)
{
    pushArg *p = (pushArg *)arg;
    json_object *obj = p->json.empty() ? nullptr : json_tokener_parse(p->json.c_str());
    STOCK(0x19fee0, void (*)(const char *, json_object *))(p->task, obj);
    record(state(stockManager));
    STOCK(0x182358, int (*)(void *))(stockManager);
    if (obj != nullptr) {
        json_object_put(obj);
    }
}

static void ourPush(void *arg)
{
    pushArg *p = (pushArg *)arg;
    json_object *obj = p->json.empty() ? nullptr : json_tokener_parse(p->json.c_str());
    multicolor_add_task(p->task, obj);
    record(state(&multicolorManager));
    multicolorManager.taskRun();
    if (obj != nullptr) {
        json_object_put(obj);
    }
}

static void stockPoint(void *arg)
{
    STOCK(0x1a0120, void (*)(const char *, const void *, size_t))("setSelected", arg, 1);
    STOCK(0x182358, int (*)(void *))(stockManager);
}

static void ourPoint(void *arg)
{
    multicolor_add_point_task("setSelected", arg, 1);
    multicolorManager.taskRun();
}

static void stockAll(void *arg)
{
    json_object *obj = json_tokener_parse((const char *)arg);
    char data = 1;
    STOCK(0x19ffdc, void (*)(const char *, json_object *, const void *, size_t))("box", obj, &data, 1);
    STOCK(0x19ffdc, void (*)(const char *, json_object *, const void *, size_t))("nosuch", nullptr, nullptr, 0);
    STOCK(0x182358, int (*)(void *))(stockManager);
    json_object_put(obj);
}

static void ourAll(void *arg)
{
    json_object *obj = json_tokener_parse((const char *)arg);
    char data = 1;
    multicolor_add_all_task("box", obj, &data, 1);
    multicolor_add_all_task("nosuch", nullptr, nullptr, 0);
    multicolorManager.taskRun();
    json_object_put(obj);
}

struct saveArg {
    const char *file;
    std::string box;
    std::string slot;
};

static void fill(filament &f)
{
    f.filamentId = "101001";
    f.remainLen = "330";
    f.brand = "Brand";
    f.name = "Name";
    f.materialType = "PLA";
    f.minTemp = 190;
    f.maxTemp = 230;
    f.pressure = "0.04";
    f.maxVSpeed = "20";
    f.color = "#0ff0000";
    f.editStatus = filament::EDIT_STATE_1;
}

static void stockSave(void *arg)
{
    saveArg *s = (saveArg *)arg;
    filament f;
    fill(f);
    modifyFileText = s->file;
    STOCK(0x180ca8, void (*)(const std::string &, const std::string &, filament &))(s->box, s->slot, f);
    json_object *read = STOCK(0x181c00, json_object *(*)(void))();
    record(std::string("readModifyFile ") + (read == nullptr ? "null" : json_object_to_json_string(read)));
    if (read != nullptr) {
        json_object_put(read);
    }
}

static void ourSave(void *arg)
{
    saveArg *s = (saveArg *)arg;
    filament f;
    fill(f);
    modifyFileText = s->file;
    saveModifyFile(s->box, s->slot, f);
    json_object *read = readModifyFile();
    record(std::string("readModifyFile ") + (read == nullptr ? "null" : json_object_to_json_string(read)));
    if (read != nullptr) {
        json_object_put(read);
    }
}

static void helpers(int (*addInt)(json_object *, std::string, unsigned int),
                    int (*addString)(json_object *, std::string, std::string))
{
    json_object *obj = json_object_new_object();
    record("ret " + std::to_string(addInt(obj, "a", 4294967289u)) + " " + std::to_string(addString(obj, "b", "x y")));
    addInt(obj, "a", 2147483647u);
    addString(obj, "", "");
    record(json_object_to_json_string(obj));
    json_object_put(obj);
}

static void stockHelpers(void *)
{
    helpers(STOCK(0x181c34, int (*)(json_object *, std::string, unsigned int)),
            STOCK(0x181c88, int (*)(json_object *, std::string, std::string)));
}

static void ourHelpers(void *)
{
    helpers(jsonAddInt, static_cast<int (*)(json_object *, std::string, std::string)>(set_string));
}

static std::string hex(const unsigned char *bytes, size_t size)
{
    std::string out;
    for (size_t i = 0; i < size; i++) {
        char two[3];
        snprintf(two, sizeof(two), "%02x", bytes[i]);
        out += two;
    }
    return out;
}

static void slots(bool (*get)(unsigned char, int, BoxSlotInfo *))
{
    for (int box = 0; box < 6; box++) {
        for (int slot = -1; slot < 5; slot++) {
            BoxSlotInfo info;
            memset(&info, 0, sizeof(info));
            int ret = get((unsigned char)box, slot, &info);
            record("slot " + std::to_string(box) + " " + std::to_string(slot) + " " + std::to_string(ret) + " " +
                   hex(reinterpret_cast<const unsigned char *>(&info), sizeof(info)));
        }
    }
}

static void stockSlot(void *) { slots(STOCK(0x1a0264, bool (*)(unsigned char, int, BoxSlotInfo *))); }

static void ourSlot(void *) { slots(multicolor_get_slot_info); }

static void insertRecorder(void *, const std::string *key, const binMaterial *value)
{
    record("insert " + *key + " " + std::to_string(value->num) + " " + value->materials +
           (value->time > 0 ? " stamped" : " unstamped"));
}

static void requestRecorder(void *, const char *path, int *count)
{
    record(std::string("request ") + (path == nullptr ? "null" : path) + " " + (count == nullptr ? "null" : "count"));
}

static int queueRecorder(const char *method, json_object *params, int tag, int flags)
{
    record(std::string("queue ") + (method == nullptr ? "null" : method) + " " + json_object_to_json_string(params) + " " +
           std::to_string(tag) + " " + std::to_string(flags));
    return 0;
}

static void stockRegistry(void *) { STOCK(0x1a02a8, void (*)(int, int, const char *))(3, 5, "PLA"); }

static void ourRegistry(void *) { multicolor_set_box_info(3, 5, "PLA"); }

static void stockMatch(void *)
{
    int count = -1;
    STOCK(0x1a022c, void (*)(const char *, int *))(nullptr, &count);
    record("count " + std::to_string(count));
}

static void ourMatch(void *)
{
    int count = -1;
    multicolor_match_file(nullptr, &count);
    record("count " + std::to_string(count));
}

static struct timespec hangLimit(void)
{
    struct timespec limit;
    clock_gettime(CLOCK_REALTIME, &limit);
    limit.tv_sec += 120;
    return limit;
}

static void worker(void *manager, void (*start)(void), void (*push)(const char *, json_object *),
                   void (*stop)(void *), const std::string &json)
{
    while (sem_trywait(&published) == 0) {
    }
    record(state(manager));
    start();
    struct timespec limit = hangLimit();
    while (((volatile unsigned char *)manager)[0x54] != 0) {
        struct timespec now;
        clock_gettime(CLOCK_REALTIME, &now);
        if (now.tv_sec >= limit.tv_sec) {
            /* no push or stop(): stop() joins a thread whose state is unknown here and could wait forever */
            record("worker never cleared notified within the hang bound");
            record(state(manager));
            return;
        }
        sched_yield();
    }
    json_object *obj = json_tokener_parse(json.c_str());
    push("box", obj);
    limit = hangLimit();
    if (sem_timedwait(&published, &limit) != 0) {
        record("worker published nothing within the hang bound");
    }
    stop(manager);
    /* notified is a race here, in stock as in ours: the worker may re-enter wait() first and take stop's notify */
    record(state(manager, false));
    json_object_put(obj);
}

static void stockWorker(void *arg)
{
    worker(stockManager, STOCK(0x19fec4, void (*)(void)), STOCK(0x19fee0, void (*)(const char *, json_object *)),
           STOCK(0x1844b8, void (*)(void *)), ((pushArg *)arg)->json);
}

static void ourWorker(void *arg)
{
    worker(&multicolorManager, multicolor_init, multicolor_add_task,
           [](void *manager) { ((materialManager *)manager)->stop(); }, ((pushArg *)arg)->json);
}

static std::vector<std::string> lines(const char *path)
{
    std::vector<std::string> out;
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
        out.push_back(line);
    }
    return out;
}

__attribute__((constructor)) static void run(void)
{
    const char *dir = getenv("K2_P1_IN");
    if (dir == nullptr) {
        return;
    }
    setvbuf(stdout, nullptr, _IONBF, 0);
    fprintf(stderr, "start\n");
    sem_init(&published, 0, 0);
    shm = (unsigned char *)mmap(nullptr, 0x100000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    static sem_t shmSem;
    sem_init(&shmSem, 0, 1);
    int *handle = (int *)0x4552d4;
    handle[0] = 1;
    handle[1] = (int)&shmSem;
    handle[2] = 0;
    handle[3] = -1;
    handle[4] = (int)shm;
    handle[5] = 0x100000;
    *(ManagerHandle **)0x464730 = mainAppHandle = &appHandle;
    *(ManagerHandle **)0x464734 = mainWebHandle = &webHandle;
    *(ManagerHandle **)0x464744 = mainDisplayHandle = &displayHandle;
    fprintf(stderr, "stock constructor\n");
    redirect(0x188aa0, (void *)insertRecorder);
    redirect(0x18e60c, (void *)requestRecorder);
    redirect(0xa9e0c, (void *)queueRecorder);
    strcpy((char *)0x45cb38, boxPath);
    strcpy((char *)0x45cc38, modifyPath);
    STOCK(0x181f18, void *(*)(void *))(stockManager);
    compare("constructed", state(stockManager) + "\n", state(&multicolorManager) + "\n");

    std::vector<std::string> boxes = lines((std::string(dir) + "/box.txt").c_str());
    std::vector<std::string> racks = lines((std::string(dir) + "/rack.txt").c_str());
    modifyFileText = nullptr;
    onBoth("taskInit", [](void *) { STOCK(0x181d18, int (*)(void *))(stockManager); },
           [](void *) { multicolorManager.taskInit(); }, nullptr);
    for (size_t i = 0; i < boxes.size(); i++) {
        pushArg p = {"box", boxes[i]};
        onBoth("box " + std::to_string(i), stockPush, ourPush, &p);
    }
    for (size_t i = 0; i < racks.size(); i++) {
        pushArg p = {"rack", racks[i]};
        onBoth("rack " + std::to_string(i), stockPush, ourPush, &p);
    }
    const char *names[][2] = {
        {"updateTnnMap", ""}, {"getRackInfo", ""}, {"modify", "{}"},
        {"modify", "{\"rackMaterial\":{\"filamentId\":\"101001\",\"color\":\"#0ff0000\"}}"},
        {"modify", "{\"Material\":{\"boxID\":\"T1\",\"materialId\":\"A\",\"filamentId\":\"101001\","
                   "\"color\":\"#0ff0000\"}}"},
        {"nosuch", ""}, {"", ""}};
    for (auto &name : names) {
        pushArg p = {name[0], name[1]};
        onBoth(std::string("task ") + name[0], stockPush, ourPush, &p);
    }
    for (int value = 0; value < 3; value++) {
        char selected = (char)value;
        onBoth("setSelected " + std::to_string(value), stockPoint, ourPoint, &selected);
    }
    if (!boxes.empty()) {
        onBoth("add_all_task", stockAll, ourAll, (void *)boxes.back().c_str());
    }
    const char *files[] = {nullptr, "{}", "{\"rackMaterial\":{\"rfid\":0,\"color\":\"#0000000\"}}",
                           "{\"Material\":[{\"boxID\":\"T2\"},{\"boxID\":\"T1\",\"list\":[{\"materialID\":\"A\"},"
                           "{\"materialID\":\"\"},{\"x\":1},{\"materialID\":\"B\",\"rfid\":1}]}]}"};
    const char *ids[][2] = {{"T1", "A"}, {"T1", "B"}, {"T1", "C"}, {"T1", "Z"}, {"T4", "A"}, {"", ""}, {"", "A"}};
    for (size_t f = 0; f < sizeof(files) / sizeof(files[0]); f++) {
        for (size_t k = 0; k < sizeof(ids) / sizeof(ids[0]); k++) {
            saveArg s = {files[f], ids[k][0], ids[k][1]};
            onBoth("saveModifyFile " + std::to_string(f) + " " + std::to_string(k), stockSave, ourSave, &s);
        }
    }
    onBoth("jsonAdd", stockHelpers, ourHelpers, nullptr);
    onBoth("get_slot_info", stockSlot, ourSlot, nullptr);
    onBoth("set_box_info", stockRegistry, ourRegistry, nullptr);
    onBoth("match_file", stockMatch, ourMatch, nullptr);
    if (!boxes.empty()) {
        pushArg p = {"box", boxes.front()};
        onBoth("worker", stockWorker, ourWorker, &p);
    }
    printf("TOTAL %d MISMATCH %d\n", total, mismatches);
    fflush(stdout);
    _exit(mismatches == 0 ? 0 : 1);
}
