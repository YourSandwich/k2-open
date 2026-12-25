/* device_manager.c of stock 1.1.8.0: five ubus objects that keep the state of USB stick, network cable, cameras, laser and USB
   keyboard. Hotplug scripts set a state, master-server gets each change as a notification. GPLv3. */
#include <signal.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <libubox/blobmsg_json.h>
#include <libubus.h>

#include "../libCrLog/CrLog.h"

#define LOG(level, line, ...) CRLOG(log_text, level, "device_manager.c", line, __VA_ARGS__)
#define NOTIFY_TIMEOUT 1000 /* ms */

struct udisk_stat {
    int mount;
    char *path;
};

struct camera_stat {
    int online;
};

static char log_text[2048];
static struct blob_buf b;
static int usb_keyboard_stat;
static int laser_stat;
static int ethernet_stat;
static struct camera_stat *camera_stat[2];
static struct udisk_stat *udisk_stat[2];
static struct ubus_context *ctx;

/* A stick with one of these four files is one of the maker's. */
static void check_wipe_all(const char *path)
{
    char file[4096] = {0};

    if (path) {
        snprintf(file, sizeof(file), "%s/%s", path, "wipe_all");
        if (access(file, F_OK) == 0) {
            remove(file);
            system("sync");
            system("echo all | nc -U /var/run/wipe.sock");
        }
    }
}

static void check_factory_stress_test(const char *path)
{
    char file[4096] = {0};

    if (path) {
        snprintf(file, sizeof(file), "%s/%s", path, "factory_stress_test");
        if (access(file, F_OK) == 0) {
            system("/usr/bin/clear_sn_mac.sh stress_test 1 && sync");
            system("reboot -f");
        }
    }
}

static void check_pcba_test(const char *path)
{
    char file[4096] = {0};

    if (path) {
        snprintf(file, sizeof(file), "%s/%s", path, "pcba_test");
        if (access(file, F_OK) == 0) {
            system("/usr/bin/clear_sn_mac.sh pcba_test 1 && sync");
            system("/usr/bin/mcu_reset.sh");
            system("reboot -f");
        }
    }
}

static void check_machine_test(const char *path)
{
    char file[4096] = {0};

    if (path) {
        snprintf(file, sizeof(file), "%s/%s", path, "machine_test");
        if (access(file, F_OK) == 0)
            system("[ -f /tmp/creality/machine_test ] || touch /tmp/creality/machine_test && /etc/init.d/app restart");
    }
}

const char *udisk_name[] = {"udisk_0", "udisk_1"};

static void pack_udisk_status(struct blob_buf *buf)
{
    void *table, *udisk;
    char *str;

    table = blobmsg_open_table(buf, "udisks");
    udisk = blobmsg_open_table(buf, udisk_name[0]);
    blobmsg_add_u32(buf, "mount", udisk_stat[0]->mount);
    blobmsg_add_string(buf, "path", udisk_stat[0]->path);
    blobmsg_close_table(buf, udisk);
    udisk = blobmsg_open_table(buf, udisk_name[1]);
    blobmsg_add_u32(buf, "mount", udisk_stat[1]->mount);
    blobmsg_add_string(buf, "path", udisk_stat[1]->path);
    blobmsg_close_table(buf, udisk);
    blobmsg_close_table(buf, table);
    str = blobmsg_format_json(buf->head, true);
    LOG(DEBUG, 74, "%s: %s", __func__, str);
    free(str);
}

enum { UDISK_MOUNT, UDISK_PATH, UDISK_MAX };

static const struct blobmsg_policy udisk_policy[] = {
    [UDISK_MOUNT] = {.name = "mount", .type = BLOBMSG_TYPE_INT32},
    [UDISK_PATH] = {.name = "path", .type = BLOBMSG_TYPE_STRING},
};

static int udisk_set_state(struct ubus_context *ctx, struct ubus_object *obj, struct ubus_request_data *req, const char *method,
                           struct blob_attr *msg)
{
    struct blob_attr *tb[UDISK_MAX];
    int mount, n;
    char *path;

    (void)req;
    (void)method;
    blobmsg_parse(udisk_policy, UDISK_MAX, tb, blob_data(msg), blob_len(msg));
    if (!tb[UDISK_MOUNT] || !tb[UDISK_PATH]) {
        LOG(ERROR, 151, "Failed to blobmsg_parse!");
        return UBUS_STATUS_INVALID_ARGUMENT;
    }
    mount = blobmsg_get_u32(tb[UDISK_MOUNT]);
    path = blobmsg_data(tb[UDISK_PATH]);
    if (!path)
        return UBUS_STATUS_UNKNOWN_ERROR;
    if (mount) {
        for (n = 0; n < 2; n++) {
            if (udisk_stat[n]->mount == 0) {
                udisk_stat[n]->mount = 1;
                if (udisk_stat[n]->path)
                    free(udisk_stat[n]->path);
                udisk_stat[n]->path = strdup(path);
                check_wipe_all(path);
                check_factory_stress_test(path);
                check_pcba_test(path);
                check_machine_test(path);
                break;
            }
        }
    } else {
        for (n = 0; n < 2; n++) {
            if (strcmp(path, udisk_stat[n]->path) == 0) {
                udisk_stat[n]->mount = 0;
                free(udisk_stat[n]->path);
                udisk_stat[n]->path = strdup("");
                break;
            }
        }
    }
    if (n == 2)
        return 0;
    LOG(INFO, 202, "%s: ubus_notify", __func__);
    blob_buf_init(&b, 0);
    pack_udisk_status(&b);
    ubus_notify(ctx, obj, "ping", b.head, NOTIFY_TIMEOUT);
    return 0;
}

static int udisk_status(struct ubus_context *ctx, struct ubus_object *obj, struct ubus_request_data *req, const char *method,
                        struct blob_attr *msg)
{
    (void)obj;
    (void)method;
    (void)msg;
    LOG(INFO, 216, "%s: ubus_send_reply", __func__);
    blob_buf_init(&b, 0);
    pack_udisk_status(&b);
    ubus_send_reply(ctx, req, b.head);
    return 0;
}

static const struct ubus_method udisk_methods[] = {
    UBUS_METHOD_NOARG("status", udisk_status),
    UBUS_METHOD("set_state", udisk_set_state, udisk_policy),
};

static struct ubus_object_type udisk_object_type = UBUS_OBJECT_TYPE("udisk", udisk_methods);

static struct ubus_object udisk_object = {
    .name = "udisk",
    .type = &udisk_object_type,
    .methods = udisk_methods,
    .n_methods = ARRAY_SIZE(udisk_methods),
};

static void add_udisk_object(void)
{
    int n, ret;

    LOG(INFO, 246, "add udisk object to ubus");
    for (n = 0; n < 2; n++) {
        udisk_stat[n] = calloc(1, sizeof(struct udisk_stat));
        if (!udisk_stat[n]) {
            LOG(ERROR, 251, "Failed to calloc memory for udisk_stat!");
            return;
        }
    }
    for (n = 0; n < 2; n++) {
        udisk_stat[n]->mount = 0;
        udisk_stat[n]->path = strdup("");
    }
    ret = ubus_add_object(ctx, &udisk_object);
    if (ret)
        LOG(ERROR, 263, "Failed to add object: %s", ubus_strerror(ret));
}

static void release_udisk(void)
{
    int n;

    LOG(INFO, 270, "release udisk resource");
    for (n = 0; n < 2; n++) {
        if (udisk_stat[n]) {
            if (udisk_stat[n]->path)
                free(udisk_stat[n]);
            free(udisk_stat[n]);
        }
    }
}

static const struct blobmsg_policy ethernet_policy[] = {{.name = "plugged", .type = BLOBMSG_TYPE_INT32}};

static int ethernet_status(struct ubus_context *ctx, struct ubus_object *obj, struct ubus_request_data *req, const char *method,
                           struct blob_attr *msg)
{
    char *str;

    (void)obj;
    (void)method;
    (void)msg;
    blob_buf_init(&b, 0);
    blobmsg_add_u32(&b, "plugged", ethernet_stat);
    str = blobmsg_format_json(b.head, true);
    LOG(INFO, 310, "%s: ubus_send_reply: %s", __func__, str);
    free(str);
    ubus_send_reply(ctx, req, b.head);
    return 0;
}

static int ethernet_set_state(struct ubus_context *ctx, struct ubus_object *obj, struct ubus_request_data *req, const char *method,
                              struct blob_attr *msg)
{
    struct blob_attr *tb[1];
    char *str;

    (void)req;
    (void)method;
    blobmsg_parse(ethernet_policy, 1, tb, blob_data(msg), blob_len(msg));
    if (!tb[0]) {
        LOG(ERROR, 327, "Failed to blobmsg_parse!");
        return UBUS_STATUS_INVALID_ARGUMENT;
    }
    ethernet_stat = !!blobmsg_get_u32(tb[0]);
    blob_buf_init(&b, 0);
    blobmsg_add_u32(&b, "plugged", ethernet_stat);
    str = blobmsg_format_json(b.head, true);
    LOG(INFO, 337, "%s: ubus_notify: %s", __func__, str);
    free(str);
    ubus_notify(ctx, obj, "ping", b.head, NOTIFY_TIMEOUT);
    return 0;
}

static const struct ubus_method ethernet_methods[] = {
    UBUS_METHOD_NOARG("status", ethernet_status),
    UBUS_METHOD("set_state", ethernet_set_state, ethernet_policy),
};

static struct ubus_object_type ethernet_object_type = UBUS_OBJECT_TYPE("ethernet", ethernet_methods);

static struct ubus_object ethernet_object = {
    .name = "ethernet",
    .type = &ethernet_object_type,
    .methods = ethernet_methods,
    .n_methods = ARRAY_SIZE(ethernet_methods),
};

static void add_ethernet_object(void)
{
    int ret;

    LOG(INFO, 364, "add ethernet object to ubus");
    ret = ubus_add_object(ctx, &ethernet_object);
    if (ret)
        LOG(ERROR, 368, "Failed to add object: %s", ubus_strerror(ret));
}

const char *camera_name[] = {"camera_main", "camera_sub"};

static void pack_camera_status(struct blob_buf *buf)
{
    void *table, *camera;
    char *str;

    table = blobmsg_open_table(buf, "cameras");
    camera = blobmsg_open_table(buf, camera_name[0]);
    blobmsg_add_u32(buf, "online", camera_stat[0]->online);
    blobmsg_close_table(buf, camera);
    camera = blobmsg_open_table(buf, camera_name[1]);
    blobmsg_add_u32(buf, "online", camera_stat[1]->online);
    blobmsg_close_table(buf, camera);
    blobmsg_close_table(buf, table);
    str = blobmsg_format_json(buf->head, true);
    LOG(DEBUG, 421, "%s: %s", __func__, str);
    free(str);
}

enum { CAMERA_TYPE, CAMERA_ONLINE, CAMERA_MAX };

static const struct blobmsg_policy camera_policy[] = {
    [CAMERA_TYPE] = {.name = "type", .type = BLOBMSG_TYPE_INT32},
    [CAMERA_ONLINE] = {.name = "online", .type = BLOBMSG_TYPE_INT32},
};

static int camera_set_state(struct ubus_context *ctx, struct ubus_object *obj, struct ubus_request_data *req, const char *method,
                            struct blob_attr *msg)
{
    struct blob_attr *tb[CAMERA_MAX];
    int type, online;

    (void)req;
    (void)method;
    blobmsg_parse(camera_policy, CAMERA_MAX, tb, blob_data(msg), blob_len(msg));
    if (!tb[CAMERA_TYPE] || !tb[CAMERA_ONLINE]) {
        LOG(ERROR, 435, "Failed to blobmsg_parse!");
        return UBUS_STATUS_INVALID_ARGUMENT;
    }
    type = blobmsg_get_u32(tb[CAMERA_TYPE]);
    online = !!blobmsg_get_u32(tb[CAMERA_ONLINE]);
    if (type == 0)
        camera_stat[0]->online = online;
    else
        camera_stat[1]->online = online;
    LOG(INFO, 449, "%s: ubus_notify", __func__);
    blob_buf_init(&b, 0);
    pack_camera_status(&b);
    ubus_notify(ctx, obj, "ping", b.head, NOTIFY_TIMEOUT);
    return 0;
}

static int camera_status(struct ubus_context *ctx, struct ubus_object *obj, struct ubus_request_data *req, const char *method,
                         struct blob_attr *msg)
{
    (void)obj;
    (void)method;
    (void)msg;
    LOG(INFO, 463, "%s: ubus_send_reply", __func__);
    blob_buf_init(&b, 0);
    pack_camera_status(&b);
    ubus_send_reply(ctx, req, b.head);
    return 0;
}

static const struct ubus_method camera_methods[] = {
    UBUS_METHOD_NOARG("status", camera_status),
    UBUS_METHOD("set_state", camera_set_state, camera_policy),
};

static struct ubus_object_type camera_object_type = UBUS_OBJECT_TYPE("camera", camera_methods);

static struct ubus_object camera_object = {
    .name = "camera",
    .type = &camera_object_type,
    .methods = camera_methods,
    .n_methods = ARRAY_SIZE(camera_methods),
};

static void add_camera_object(void)
{
    int n, ret;

    LOG(INFO, 493, "add camera object to ubus");
    for (n = 0; n < 2; n++) {
        camera_stat[n] = calloc(1, sizeof(struct camera_stat));
        if (!camera_stat[n]) {
            LOG(ERROR, 498, "Failed to calloc memory for camera_stat!");
            return;
        }
    }
    for (n = 0; n < 2; n++) {
        camera_stat[n]->online = 0;
    }
    ret = ubus_add_object(ctx, &camera_object);
    if (ret)
        LOG(ERROR, 508, "Failed to add object: %s", ubus_strerror(ret));
}

static void release_camera(void)
{
    int n;

    LOG(INFO, 515, "release camera resource");
    for (n = 0; n < 2; n++) {
        if (camera_stat[n])
            free(camera_stat[n]);
    }
}

static const struct blobmsg_policy laser_policy[] = {{.name = "laser_plugged", .type = BLOBMSG_TYPE_INT32}};

static int laser_status(struct ubus_context *ctx, struct ubus_object *obj, struct ubus_request_data *req, const char *method,
                        struct blob_attr *msg)
{
    char *str;

    (void)obj;
    (void)method;
    (void)msg;
    blob_buf_init(&b, 0);
    blobmsg_add_u32(&b, "laser_plugged", laser_stat);
    str = blobmsg_format_json(b.head, true);
    LOG(INFO, 548, "%s: ubus_send_reply: %s", __func__, str);
    free(str);
    ubus_send_reply(ctx, req, b.head);
    return 0;
}

static int laser_set_state(struct ubus_context *ctx, struct ubus_object *obj, struct ubus_request_data *req, const char *method,
                           struct blob_attr *msg)
{
    struct blob_attr *tb[1];
    char *str;

    (void)req;
    (void)method;
    blobmsg_parse(laser_policy, 1, tb, blob_data(msg), blob_len(msg));
    if (!tb[0]) {
        LOG(ERROR, 565, "Failed to blobmsg_parse!");
        return UBUS_STATUS_INVALID_ARGUMENT;
    }
    laser_stat = !!blobmsg_get_u32(tb[0]);
    blob_buf_init(&b, 0);
    blobmsg_add_u32(&b, "laser_plugged", laser_stat);
    str = blobmsg_format_json(b.head, true);
    LOG(INFO, 575, "%s: ubus_notify: %s", __func__, str);
    free(str);
    ubus_notify(ctx, obj, "ping", b.head, NOTIFY_TIMEOUT);
    return 0;
}

static const struct ubus_method laser_methods[] = {
    UBUS_METHOD_NOARG("status", laser_status),
    UBUS_METHOD("set_state", laser_set_state, laser_policy),
};

static struct ubus_object_type laser_object_type = UBUS_OBJECT_TYPE("laser", laser_methods);

static struct ubus_object laser_object = {
    .name = "laser",
    .type = &laser_object_type,
    .methods = laser_methods,
    .n_methods = ARRAY_SIZE(laser_methods),
};

static void add_laser_object(void)
{
    int ret;

    LOG(INFO, 602, "add laser object to ubus");
    ret = ubus_add_object(ctx, &laser_object);
    if (ret)
        LOG(ERROR, 606, "Failed to add object: %s", ubus_strerror(ret));
}

static const struct blobmsg_policy usb_keyboard_policy[] = {{.name = "usb_keyboard_plugged", .type = BLOBMSG_TYPE_INT32}};

static int usb_keyboard_status(struct ubus_context *ctx, struct ubus_object *obj, struct ubus_request_data *req, const char *method,
                               struct blob_attr *msg)
{
    char *str;

    (void)obj;
    (void)method;
    (void)msg;
    blob_buf_init(&b, 0);
    blobmsg_add_u32(&b, "usb_keyboard_plugged", usb_keyboard_stat);
    str = blobmsg_format_json(b.head, true);
    LOG(INFO, 635, "%s: ubus_send_reply: %s", __func__, str);
    free(str);
    ubus_send_reply(ctx, req, b.head);
    return 0;
}

static int usb_keyboard_set_state(struct ubus_context *ctx, struct ubus_object *obj, struct ubus_request_data *req, const char *method,
                                  struct blob_attr *msg)
{
    struct blob_attr *tb[1];
    char *str;

    (void)req;
    (void)method;
    blobmsg_parse(usb_keyboard_policy, 1, tb, blob_data(msg), blob_len(msg));
    if (!tb[0]) {
        LOG(ERROR, 652, "Failed to blobmsg_parse!");
        return UBUS_STATUS_INVALID_ARGUMENT;
    }
    usb_keyboard_stat = !!blobmsg_get_u32(tb[0]);
    blob_buf_init(&b, 0);
    blobmsg_add_u32(&b, "usb_keyboard_plugged", usb_keyboard_stat);
    str = blobmsg_format_json(b.head, true);
    LOG(INFO, 662, "%s: ubus_notify: %s", __func__, str);
    free(str);
    ubus_notify(ctx, obj, "ping", b.head, NOTIFY_TIMEOUT);
    return 0;
}

static const struct ubus_method usb_keyboard_methods[] = {
    UBUS_METHOD_NOARG("status", usb_keyboard_status),
    UBUS_METHOD("set_state", usb_keyboard_set_state, usb_keyboard_policy),
};

static struct ubus_object_type usb_keyboard_object_type = UBUS_OBJECT_TYPE("usb_keyboard", usb_keyboard_methods);

static struct ubus_object usb_keyboard_object = {
    .name = "usb_keyboard",
    .type = &usb_keyboard_object_type,
    .methods = usb_keyboard_methods,
    .n_methods = ARRAY_SIZE(usb_keyboard_methods),
};

static void add_usb_keyboard_object(void)
{
    int ret;

    LOG(INFO, 689, "add usb_keyboard object to ubus");
    ret = ubus_add_object(ctx, &usb_keyboard_object);
    if (ret)
        LOG(ERROR, 693, "Failed to add object: %s", ubus_strerror(ret));
}

static void signal_handler(int sig)
{
    LOG(INFO, 698, "Get signal: %s", strsignal(sig));
    CrLogClose();
    exit(1);
}

int main(int argc, char **argv)
{
    const char *ubus_socket = NULL;
    int ch, ret;

    while ((ch = getopt(argc, argv, "cs:")) != -1) {
        switch (ch) {
        case 's':
            ubus_socket = optarg;
            break;
        default:
            break;
        }
    }
    CrLogOpen("/mnt/UDISK/creality/userdata/log/", "device_manager");
    uloop_init();
    signal(SIGPIPE, SIG_IGN);
    signal(SIGSEGV, signal_handler);
    ctx = ubus_connect(ubus_socket);
    if (!ctx) {
        LOG(ERROR, 731, "Failed to connect to ubus");
        return -1;
    }
    ubus_add_uloop(ctx);
    add_udisk_object();
    add_ethernet_object();
    add_camera_object();
    add_laser_object();
    add_usb_keyboard_object();
    ret = uloop_run();
    LOG(ERROR, 744, "uloop status : %d", ret);
    release_udisk();
    release_camera();
    ubus_free(ctx);
    uloop_done();
    CrLogClose();
    return 0;
}
