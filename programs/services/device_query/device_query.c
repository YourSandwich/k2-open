/* device_query of stock 1.1.8.0, 0x10890-0x10d64 and 0x10e54-0x10f6c: prints the state of the five things device_manager watches,
   then every change it hears of. After examples/client.c of ubus, Copyright (C) 2011 Felix Fietkau, LGPL-2.1, whose section 3
   allows the GPL in its place. GPLv3. */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include <libubox/blobmsg_json.h>
#include <libubus.h>

#define QUERY_TIMEOUT 1000 /* ms */

static struct ubus_context *ctx;

/* One watched object: prints the answer to its method "status" and each notification it sends. */
#define DEVICE(name)                                                                                                   \
    static void name##_status(struct ubus_request *req, int type, struct blob_attr *msg)                               \
    {                                                                                                                  \
        (void)req;                                                                                                     \
        (void)type;                                                                                                    \
        if (!msg)                                                                                                      \
            return;                                                                                                    \
        char *str = blobmsg_format_json_indent(msg, true, 0);                                                          \
        printf("%s\n", str);                                                                                           \
        free(str);                                                                                                     \
    }                                                                                                                  \
                                                                                                                       \
    static int name##_changed(struct ubus_context *ctx, struct ubus_object *obj, struct ubus_request_data *req,        \
                              const char *method, struct blob_attr *msg)                                               \
    {                                                                                                                  \
        (void)ctx;                                                                                                     \
        (void)obj;                                                                                                     \
        (void)req;                                                                                                     \
        (void)method;                                                                                                  \
        if (!msg)                                                                                                      \
            return -1;                                                                                                 \
        char *str = blobmsg_format_json_indent(msg, true, 0);                                                          \
        printf("%s\n", str);                                                                                           \
        free(str);                                                                                                     \
        return 0;                                                                                                      \
    }                                                                                                                  \
                                                                                                                       \
    static struct ubus_subscriber name##_subscriber = {.cb = name##_changed};                                          \
                                                                                                                       \
    static void name##_watch(void)                                                                                     \
    {                                                                                                                  \
        uint32_t id;                                                                                                   \
        int ret;                                                                                                       \
                                                                                                                       \
        if (ubus_lookup_id(ctx, #name, &id)) {                                                                         \
            fprintf(stderr, "Failed to look up " #name " object\n");                                                   \
            return;                                                                                                    \
        }                                                                                                              \
        ubus_invoke(ctx, id, "status", NULL, name##_status, NULL, QUERY_TIMEOUT);                                      \
        ret = ubus_register_subscriber(ctx, &name##_subscriber);                                                       \
        if (ret)                                                                                                       \
            fprintf(stderr, "Failed to add ubus_register_subscriber: %s\n", ubus_strerror(ret));                       \
        ret = ubus_subscribe(ctx, &name##_subscriber, id);                                                             \
        if (ret)                                                                                                       \
            fprintf(stderr, "Failed to ubus_subscribe: %s\n", ubus_strerror(ret));                                     \
    }

DEVICE(udisk)
DEVICE(ethernet)
DEVICE(camera)
DEVICE(laser)
DEVICE(usb_keyboard)

int main(int argc, char **argv)
{
    const char *ubus_socket = NULL;
    int ch;

    while ((ch = getopt(argc, argv, "s:")) != -1) {
        switch (ch) {
        case 's':
            ubus_socket = optarg;
            break;
        }
    }

    uloop_init();
    ctx = ubus_connect(ubus_socket);
    if (!ctx) {
        fprintf(stderr, "Failed to connect to ubus\n");
        return -1;
    }
    ubus_add_uloop(ctx);
    udisk_watch();
    ethernet_watch();
    camera_watch();
    laser_watch();
    usb_keyboard_watch();
    uloop_run();
    ubus_free(ctx);
    uloop_done();
    return 0;
}
