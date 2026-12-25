/* Message/ServerMessage.c of stock 1.1.8.0's upgrade-server: master-server sends it a list of update files, it runs
 * Creality's scripts for the CFS, the main board and the system one after the other and reports each step. It writes
 * no flash itself. GPLv3. */
#include "ServerMessage.h"

#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <sys/stat.h>
#include <unistd.h>

#include <json-c/json.h>

#include "FileManager.h"
#define MSG_FRAME_NUMBER unsigned int
#include "MsgFrame.h"
#include "ShareStatePicture.h"
#include "SystemCmd.h"
#include "SystemServer.pb-c.h"
#include "UpgradeServer.pb-c.h"
#include "logc.h"

#define CFS_UPDATE "/tmp/cfs_update.json"      /* what mcu_update reads */
#define CFS_RESULT "/tmp/.485_mcu_version"     /* what it leaves */

enum { QUEUE_IN = 0x01054113, QUEUE_OUT = 0x010540ec, QUEUE_FLAGS = 0x3b6 };
enum { MSG_ORIGIN_UPGRADE_SERVER = 55 };
enum {
    MSG_SERVER_TEST = 1600,
    MSG_SERVER_TEST_REPLY,
    MSG_UPGRADE,
    MSG_PROGRESS,
    MSG_ASK_VERSION,
    MSG_VERSION,
    MSG_MANAGER_TEST = 5000,
};
enum { DEVICE_SYSTEM = 0, DEVICE_MCU = 1, DEVICE_CFS_FIRST = 4, DEVICE_CFS_LAST = 7 };
enum { STATE_DONE = 7, STATE_RUNNING = 8, STATE_FAILED = 9, STATE_WAITING = 11 };

static int queueIn = -1;
static int queueOut = -1;
static pthread_t messageThread;
static UpgradeInfoList *upgradeList;
static SystemCmdShm stateShm;
static SystemConfig systemConfig;

static void HandleServerTest(MsgFrame *msg)
{
    ServerTest *test = server_test__unpack(NULL, msg->len, msg->data);
    if (test == NULL) {
        logcImpl(2, "Message/ServerMessage.c:84", "unpack failed\n");
        return;
    }
    logcImpl(1, "Message/ServerMessage.c:88", "dialogue = %s\n", test->dialogue);
    server_test__free_unpacked(test, NULL);
    ServerTest reply = SERVER_TEST__INIT;
    reply.dialogue = "I am upgrade server!";
    unsigned char packed[MSG_FRAME_DATA] = {0};
    size_t len = server_test__pack(&reply, packed);
    MsgFrame frame;
    memset(&frame, 0, sizeof(frame));
    frame.mtype = 1;
    frame.origin = MSG_ORIGIN_UPGRADE_SERVER;
    frame.cmd = MSG_SERVER_TEST_REPLY;
    frame.len = len;
    memcpy(frame.data, packed, len < MSG_FRAME_DATA ? len : MSG_FRAME_DATA);
    SendToManager(&frame, len + offsetof(MsgFrame, data));
}

static void HandleManagerTest(MsgFrame *msg)
{
    ManagerTest *test = manager_test__unpack(NULL, msg->len, msg->data);
    if (test == NULL) {
        logcImpl(2, "Message/ServerMessage.c:112", "unpack failed\n");
        return;
    }
    logcImpl(1, "Message/ServerMessage.c:116", "dialogue = %s\n", test->dialogue);
    manager_test__free_unpacked(test, NULL);
}

static void SendProgress(UpgradeInfo **infos, size_t count)
{
    UpgradeInfoList list = UPGRADE_INFO_LIST__INIT;
    list.n_local = count;
    list.local = infos;
    unsigned char packed[MSG_FRAME_DATA] = {0};
    size_t len = upgrade_info_list__pack(&list, packed);
    MsgFrame frame;
    memset(&frame, 0, sizeof(frame));
    frame.mtype = 1;
    frame.origin = MSG_ORIGIN_UPGRADE_SERVER;
    frame.cmd = MSG_PROGRESS;
    frame.len = len;
    memcpy(frame.data, packed, len < MSG_FRAME_DATA ? len : MSG_FRAME_DATA);
    SendToManager(&frame, len + offsetof(MsgFrame, data));
}

/* The answers start as the orders, each waiting. */
static void InitProgress(UpgradeInfoList *list, UpgradeInfo **infos)
{
    for (size_t i = 0; i < list->n_local; i++) {
        UpgradeInfo *order = list->local[i];
        if (order == NULL) {
            continue;
        }
        logcImpl(1, "Message/ServerMessage.c:153", "[%d] upgrade path = %s", i, order->imagepath.data);
        UpgradeInfo *info = infos[i];
        upgrade_info__init(info);
        info->devicetype = order->devicetype;
        info->has_state = 1;
        info->state = STATE_WAITING;
        info->has_progress = 1;
        info->progress = 0;
        if (order->has_dark) {
            info->has_dark = 1;
            info->dark = order->dark;
        }
        if (order->has_url) {
            info->has_url = 1;
            info->url.data = order->url.data;
            info->url.len = order->url.len;
        }
        if (order->has_force) {
            info->has_force = 1;
            info->force = order->force;
        }
    }
    SendProgress(infos, list->n_local);
}

/* Of the file without the six bytes behind its first 524, where the checksum itself and the length stand. */
static unsigned short Crc16(unsigned char *data, unsigned int length)
{
    unsigned short crc = 0;
    for (unsigned int i = 0; i < length; i++) {
        crc ^= data[i] << 8;
        for (int bit = 0; bit < 8; bit++) {
            if (crc & 0x8000) {
                crc = (crc << 1) ^ 0x8005;
            } else {
                crc = crc << 1;
            }
        }
    }
    return crc;
}

unsigned short CountCrc16(const char *path)
{
    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        logcImpl(2, "Message/ServerMessage.c:195", "open '%s' file fail\n", path);
        return 0;
    }
    fseek(file, 0, SEEK_END);
    int size = ftell(file);
    fseek(file, 0, SEEK_SET);
    unsigned char data[size + 1];
    memset(data, 0, size + 1);
    if (fread(data, 1, 524, file) != 524) {
        fclose(file);
        return 0;
    }
    fseek(file, 6, SEEK_CUR);
    int length = 530;
    int count = 0;
    while ((count = fread(&data[length], 1, 4096, file)) != 0) {
        length += count;
    }
    fclose(file);
    return Crc16(data, length);
}

static bool CheckCfsImage(UpgradeInfo *order)
{
    char path[4096];
    memset(path, 0, sizeof(path));
    memcpy(path, order->imagepath.data, order->imagepath.len);
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        logcImpl(2, "Message/ServerMessage.c:252", "image file open failed = %s\n", path);
        return false;
    }
    unsigned char head[19] = {0};
    fseek(file, 512, SEEK_SET);
    fread(head, 1, 18, file);
    fclose(file);
    char version[13] = {0};
    memcpy(version, head, 12);
    logcImpl(1, "Message/ServerMessage.c:266", "cfs app version = %s", version);
    unsigned short crc = head[12] + (head[13] << 8);
    logcImpl(1, "Message/ServerMessage.c:272", "cfs crc16 check = %x", crc);
    int length = head[17] << 24;
    length += head[16] << 16;
    length += head[15] << 8;
    length += head[14];
    logcImpl(1, "Message/ServerMessage.c:281", "cfs file lenght = %d", length);
    struct stat state;
    lstat(path, &state);
    logcImpl(1, "Message/ServerMessage.c:286", "get cfs file lenght = %d", state.st_size);
    if (state.st_size != length) {
        logcImpl(2, "Message/ServerMessage.c:288", "upgrade file size check fail\n");
        return false;
    }
    unsigned short counted = CountCrc16(path);
    logcImpl(1, "Message/ServerMessage.c:294", "get cfs count crc16 = %x\n", counted);
    if (crc != counted) {
        logcImpl(2, "Message/ServerMessage.c:296", "upgrade file crc16 check fail\n");
        return false;
    }
    return true;
}

/* {"CFSs": [{"uuid", "fw"}]} for mcu_update; returns how many there are. */
static int WriteCfsUpdate(UpgradeInfoList *list, UpgradeInfo **infos)
{
    struct json_object *boxes = json_object_new_array();
    for (int i = 0; (size_t)i < list->n_local; i++) {
        UpgradeInfo *order = list->local[i];
        if (order == NULL || infos[i]->state != STATE_RUNNING) {
            continue;
        }
        if (order->uuid.len <= 1) {
            logcImpl(2, "Message/ServerMessage.c:326", "no uuid");
            infos[i]->state = STATE_FAILED;
        } else if (CheckCfsImage(order)) {
            struct json_object *box = json_object_new_object();
            json_object_object_add(box, "uuid", json_object_new_string_len((char *)order->uuid.data, order->uuid.len));
            json_object_object_add(box, "fw",
                                   json_object_new_string_len((char *)order->imagepath.data, order->imagepath.len));
            json_object_array_add(boxes, box);
        } else {
            infos[i]->state = STATE_FAILED;
        }
    }
    int count = json_object_array_length(boxes);
    struct json_object *root = json_object_new_object();
    json_object_object_add(root, "CFSs", boxes);
    logcImpl(1, "Message/ServerMessage.c:346", "cfs_update = %s",
             json_object_to_json_string_ext(root, JSON_C_TO_STRING_NOSLASHESCAPE));
    json_object_to_file_ext(CFS_UPDATE, root, JSON_C_TO_STRING_NOSLASHESCAPE);
    json_object_put(root);
    return count;
}

/* The orders in CFS_UPDATE stay when mcu_update left no result. */
static void ReadCfsResult(UpgradeInfoList *list, UpgradeInfo **infos)
{
    if (access(CFS_RESULT, F_OK) != 0) {
        return;
    }
    struct json_object *root = json_object_from_file(CFS_RESULT);
    if (root != NULL) {
        struct json_object *boxes = SystemCmdJsonGet(root, "CFSs", json_type_array);
        if (boxes != NULL) {
            for (int i = 0; (size_t)i < json_object_array_length(boxes); i++) {
                struct json_object *box = json_object_array_get_idx(boxes, i);
                struct json_object *uuid = SystemCmdJsonGet(box, "uuid", json_type_string);
                if (uuid == NULL) {
                    continue;
                }
                const char *text = json_object_get_string(uuid);
                for (int j = 0; (size_t)j < list->n_local; j++) {
                    UpgradeInfo *order = list->local[j];
                    if (order == NULL) {
                        continue;
                    }
                    char name[256];
                    memset(name, 0, sizeof(name));
                    memcpy(name, order->uuid.data, order->uuid.len);
                    if (strcmp(text, name) != 0) {
                        continue;
                    }
                    if (infos[j]->state != STATE_RUNNING) {
                        break;
                    }
                    logcImpl(1, "Message/ServerMessage.c:396", "upgrade result uuid = %s", text);
                    struct json_object *update = SystemCmdJsonGet(box, "update", json_type_string);
                    if (update == NULL) {
                        logcImpl(1, "Message/ServerMessage.c:401", "get upgrade info update fail\n");
                        break;
                    }
                    const char *result = json_object_get_string(update);
                    logcImpl(1, "Message/ServerMessage.c:407", "cfs update result = %s", result);
                    if (strstr(result, "ok") != NULL || strstr(result, "done") != NULL) {
                        infos[j]->state = STATE_DONE;
                    }
                    break;
                }
            }
        }
        json_object_put(root);
    }
    remove(CFS_UPDATE);
}

static void UpgradeCfs(UpgradeInfoList *list, UpgradeInfo **infos)
{
    bool isNeeded = false;
    logcImpl(1, "Message/ServerMessage.c:431", "check box upgrade\n");
    for (int i = 0; (size_t)i < list->n_local; i++) {
        UpgradeInfo *order = list->local[i];
        if (order == NULL) {
            continue;
        }
        if (order->devicetype >= DEVICE_CFS_FIRST && order->devicetype <= DEVICE_CFS_LAST) {
            infos[i]->state = STATE_RUNNING;
            isNeeded = true;
        }
    }
    if (!isNeeded) {
        return;
    }
    logcImpl(1, "Message/ServerMessage.c:453", "start box upgrade ...");
    SendProgress(infos, list->n_local);
    int retries = 3;
    while (retries != 0) {
        if (WriteCfsUpdate(list, infos) == 0) {
            break;
        }
        system("/etc/init.d/klipper stop");
        system("/usr/bin/mcu_reset.sh");
        system("CFS=1 /etc/init.d/mcu_update start");
        ReadCfsResult(list, infos);
        bool isDone = true;
        for (int i = 0; (size_t)i < list->n_local; i++) {
            if (infos[i]->state == STATE_RUNNING) {
                isDone = false;
            }
        }
        logcImpl(1, "Message/ServerMessage.c:479", "retriesNumber = %d\n", retries);
        if (isDone) {
            break;
        }
        retries--;
    }
    for (int i = 0; (size_t)i < list->n_local; i++) {
        if (infos[i] != NULL && infos[i]->state == STATE_RUNNING) {
            infos[i]->state = STATE_FAILED;
        }
    }
    logcImpl(1, "Message/ServerMessage.c:494", "box upgrade finish\n");
    SendProgress(infos, list->n_local);
}

static void UpgradeMcu(UpgradeInfoList *list, UpgradeInfo **infos)
{
    char path[256] = {0};
    logcImpl(1, "Message/ServerMessage.c:513", "check mcu upgrade\n");
    int index = -1;
    for (int i = 0; (size_t)i < list->n_local; i++) {
        UpgradeInfo *order = list->local[i];
        if (order != NULL && order->devicetype == DEVICE_MCU) {
            infos[i]->state = STATE_RUNNING;
            index = i;
            break;
        }
    }
    if (index < 0) {
        return;
    }
    memcpy(path, infos[index]->imagepath.data, infos[index]->imagepath.len);
    logcImpl(1, "Message/ServerMessage.c:534", "start mcu upgrade ...");
    SendProgress(infos, list->n_local);
    logcImpl(1, "Message/ServerMessage.c:537", "upgrade image path = %s\n", path);
    char command[512] = {0};
    snprintf(command, sizeof(command), "cp '%s' '%s' && sync", path, FileManagerGetMcuBinPath());
    char output[1024] = {0};
    if (!SystemCmdGetOutput(command, output, sizeof(output))) {
        logcImpl(2, "Message/ServerMessage.c:545", "system fail! res = %s\n", output);
    }
    logcImpl(1, "Message/ServerMessage.c:548", "mcu1 SWD upgrade ...");
    memset(output, 0, sizeof(output));
    if (!SystemCmdGetOutput(FileManagerGetSwdUpdateCmd(), output, sizeof(output))) {
        logcImpl(2, "Message/ServerMessage.c:552", "system fail! res = %s\n", output);
    }
    logcImpl(1, "Message/ServerMessage.c:554", "swd cmd = %s", FileManagerGetSwdUpdateCmd());
    int asked = 0;
    bool isRepeated = false;
    bool isReset = false;
    sleep(3);
    while (1) {
        asked++;
        if (asked >= 10) {
            if (isRepeated) {
                if (isReset) {
                    logcImpl(1, "Message/ServerMessage.c:571", "mcu upgrade fail!!\n");
                    break;
                }
                logcImpl(2, "Message/ServerMessage.c:575", "reset host mcu\n");
                usleep(500000);
                isReset = true;
                isRepeated = false;
            } else {
                isRepeated = true;
            }
            memset(output, 0, sizeof(output));
            if (!SystemCmdGetOutput(FileManagerGetSwdUpdateCmd(), output, sizeof(output))) {
                logcImpl(2, "Message/ServerMessage.c:585", "system fail! res = %s\n", output);
            }
            asked = 0;
            logcImpl(1, "Message/ServerMessage.c:587", "swd cmd = %s", FileManagerGetSwdUpdateCmd());
            sleep(3);
        }
        char progress[10] = {0};
        if (!SystemCmdGetOutput(FileManagerGetSwdUpdateProgressCmd(), progress, sizeof(progress))) {
            logcImpl(2, "Message/ServerMessage.c:597", "system fail! res = %s\n", progress);
        }
        logcImpl(1, "Message/ServerMessage.c:601", "swd progress = %s", progress);
        infos[index]->state = STATE_FAILED;
        if (strstr(progress, "100") != NULL) {
            infos[index]->state = STATE_DONE;
            break;
        }
        sleep(1);
    }
    if (infos[index]->state == STATE_DONE) {
        logcImpl(1, "Message/ServerMessage.c:613", "mcu upgrade success!!\n\n");
    } else {
        logcImpl(3, "Message/ServerMessage.c:614", "mcu upgrade fail\n\n");
    }
    SendProgress(infos, list->n_local);
}

static void UpgradeSystem(UpgradeInfoList *list, UpgradeInfo **infos)
{
    char path[256] = {0};
    logcImpl(1, "Message/ServerMessage.c:629", "check system upgrade\n");
    int index = -1;
    for (int i = 0; (size_t)i < list->n_local; i++) {
        UpgradeInfo *order = list->local[i];
        if (order != NULL && order->devicetype == DEVICE_SYSTEM) {
            infos[i]->state = STATE_RUNNING;
            index = i;
            break;
        }
    }
    if (index < 0) {
        return;
    }
    memcpy(path, list->local[index]->imagepath.data, list->local[index]->imagepath.len);
    logcImpl(1, "Message/ServerMessage.c:650", "start system upgrade ...");
    SendProgress(infos, list->n_local);
    logcImpl(1, "Message/ServerMessage.c:653", "upgrade image path = %s\n", path);
    char output[1024] = {0};
    if (!SystemCmdGetOutput("sync", output, sizeof(output))) {
        logcImpl(2, "Message/ServerMessage.c:658", "system fail! res = %s\n", output);
    }
    char command[512] = {0};
    snprintf(command, sizeof(command), "%s '%s'", FileManagerGetOtaLocalUpdateScript(), path);
    logcImpl(1, "Message/ServerMessage.c:663", "upgradeCmd = %s\n", command);
    char result[0x100000] = {0};
    SystemCmdGetOutput(command, result, sizeof(result));
    logcImpl(1, "Message/ServerMessage.c:672", "upgrade result len = %d", strlen(result));
    infos[index]->state = STATE_FAILED;
    char *line = strtok(result, "\n");
    while (line != NULL) {
        logcImpl(1, "Message/ServerMessage.c:678", "%s", line);
        if (strstr(line, "ota update ok") != NULL) {
            infos[index]->state = STATE_DONE;
        }
        line = strtok(NULL, "\n");
    }
    if (infos[index]->state == STATE_DONE) {
        logcImpl(1, "Message/ServerMessage.c:684", "system upgrade success\n\n");
    } else {
        logcImpl(3, "Message/ServerMessage.c:685", "system upgrade fail\n\n");
    }
    SendProgress(infos, list->n_local);
}

static void *UpgradeThread(void *arg)
{
    (void)arg;
    int count = upgradeList->n_local;
    UpgradeInfo infos[count];
    UpgradeInfo *pointers[count];
    for (int i = 0; i < count; i++) {
        pointers[i] = &infos[i];
    }
    InitProgress(upgradeList, pointers);
    UpgradeCfs(upgradeList, pointers);
    UpgradeMcu(upgradeList, pointers);
    UpgradeSystem(upgradeList, pointers);
    upgrade_info_list__free_unpacked(upgradeList, NULL);
    upgradeList = NULL;
    pthread_detach(pthread_self());
    return NULL;
}

static void HandleUpgrade(MsgFrame *msg)
{
    if (upgradeList != NULL) {
        upgrade_info_list__free_unpacked(upgradeList, NULL);
        upgradeList = NULL;
    }
    upgradeList = upgrade_info_list__unpack(NULL, msg->len, msg->data);
    if (upgradeList == NULL) {
        logcImpl(2, "Message/ServerMessage.c:733", "unpack failed\n");
        return;
    }
    logcImpl(1, "Message/ServerMessage.c:737", "Receive an upgrade request, check if an upgrade is required\n");
    pthread_t thread;
    if (pthread_create(&thread, NULL, UpgradeThread, NULL) != 0) {
        logcImpl(3, "Message/ServerMessage.c:741", "create pthread error!\n");
    }
}

static void HandleVersion(void)
{
    if (stateShm.status != 1) {
        stateShm = SystemCmdShmOpen("/device_state_sem", "/device_state_shm", 0, 0);
    }
    ShareStatePicture picture;
    memset(&picture, 0, sizeof(picture));
    SystemCmdShmRead(&stateShm, &picture, sizeof(picture));
    memcpy(&systemConfig, &picture.systemConfig, sizeof(systemConfig));
    logcImpl(1, "Message/ServerMessage.c:765", "version; sys = %s, hw = %s, model = %d, str = %s, creality_num = %d",
             systemConfig.sysVersion, systemConfig.hwVersion, systemConfig.model, systemConfig.modelStr,
             systemConfig.crealityNum);
}

static void HandleMessage(void)
{
    MsgFrame msg;
    int length = msgrcv(queueIn, &msg, sizeof(msg), 0, 0);
    if (length <= 0) {
        return;
    }
    logcImpl(1, "Message/ServerMessage.c:784", "package len = %ld, origin %d, cmd %d, message len %ld", length,
             msg.origin, msg.cmd, msg.len);
    switch (msg.cmd) {
    case MSG_SERVER_TEST:
        HandleServerTest(&msg);
        break;
    case MSG_MANAGER_TEST:
        HandleManagerTest(&msg);
        break;
    case MSG_UPGRADE:
        HandleUpgrade(&msg);
        break;
    case MSG_VERSION:
        HandleVersion();
        break;
    default:
        logcImpl(2, "Message/ServerMessage.c:796", "msg cmd file !!! origin %d, cmd %d\n", msg.origin, msg.cmd);
        break;
    }
}

static void EmptyQueue(void)
{
    MsgFrame msg;
    while (msgrcv(queueIn, &msg, sizeof(msg), 0, IPC_NOWAIT) != -1) {
    }
    logcImpl(1, "Message/ServerMessage.c:816", "The message queue has been emptied");
}

static void AskVersion(void)
{
    MsgFrame frame;
    memset(&frame, 0, sizeof(frame));
    frame.mtype = 1;
    frame.origin = MSG_ORIGIN_UPGRADE_SERVER;
    frame.cmd = MSG_ASK_VERSION;
    frame.len = 0;
    SendToManager(&frame, offsetof(MsgFrame, data));
}

static void *MessageThread(void *arg)
{
    (void)arg;
    queueOut = msgget(QUEUE_OUT, QUEUE_FLAGS);
    if (queueOut == -1) {
        logcImpl(3, "Message/ServerMessage.c:845", "errno = %s\n", strerror(errno));
        logcImpl(3, "Message/ServerMessage.c:846", "create manager msg queue fail\n");
    }
    queueIn = msgget(QUEUE_IN, QUEUE_FLAGS);
    if (queueIn == -1) {
        logcImpl(3, "Message/ServerMessage.c:851", "errno = %s\n", strerror(errno));
        logcImpl(3, "Message/ServerMessage.c:852", "create manager msg queue fail\n");
    }
    EmptyQueue();
    AskVersion();
    while (1) {
        HandleMessage();
        usleep(10000);
    }
    return NULL;
}

pthread_t *ServerMessageInit(void *arg)
{
    logcImpl(1, "Message/ServerMessage.c:876", "upgrade server init");
    if (pthread_create(&messageThread, NULL, MessageThread, arg) != 0) {
        logcImpl(3, "Message/ServerMessage.c:881", "create pthread error!\n");
        return NULL;
    }
    return &messageThread;
}

int ServerMessageSend(void *msg, size_t len)
{
    if (queueIn == -1) {
        logcImpl(2, "Message/ServerMessage.c:898", "message queue or semaphore not created\n");
        return -1;
    }
    int sent = msgsnd(queueIn, msg, len, IPC_NOWAIT);
    if (sent == -1) {
        logcImpl(2, "Message/ServerMessage.c:905", "send msg fail, %s\n", strerror(errno));
    }
    return sent;
}

int SendToManager(void *msg, size_t len)
{
    if (queueOut == -1) {
        logcImpl(2, "Message/ServerMessage.c:921", "message queue or semaphore not created\n");
        return -1;
    }
    int sent = msgsnd(queueOut, msg, len, IPC_NOWAIT);
    if (sent == -1) {
        logcImpl(2, "Message/ServerMessage.c:928", "send msg fail, %s\n", strerror(errno));
    }
    return sent;
}

int ServerMessageRelease(void)
{
    SystemCmdShmRelease(&stateShm);
    return 0;
}
