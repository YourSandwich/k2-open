/* ubus_call of stock 1.1.8.0: OpenWrt's ubus command line tool cut down to one call of an object's method. After cli.c of ubus,
   Copyright (C) 2011 Felix Fietkau, LGPL-2.1, whose section 3 allows the GPL in its place. GPLv3. */
#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <libubox/blobmsg_json.h>
#include <libubus.h>

static struct blob_buf b;
static bool simple_output = false;

static void receive_call_result_data(struct ubus_request *req, int type, struct blob_attr *msg)
{
    char *str;

    (void)req;
    (void)type;
    if (!msg)
        return;
    str = blobmsg_format_json_indent(msg, true, simple_output ? -1 : 0);
    printf("%s\n", str);
    free(str);
}

static int usage(const char *prog)
{
    fprintf(stderr,
            "Usage: %s [<options>] [arguments...]\n"
            "Options:\n"
            " -s <socket>:        Set the unix domain socket to connect to\n"
            " -S:            Use simplified output (for scripts)\n"
            "\narguments:\n"
            " - udisk set_state <mount> <path>    Call udisk set_state method\n\n",
            prog);
    return 1;
}

static int call(struct ubus_context *ctx, int argc, char **argv)
{
    const char *object, *method;
    uint32_t id;
    int ret;

    if (argc < 4)
        return -1;
    object = argv[0];
    method = argv[1];
    blob_buf_init(&b, 0);
    if (strcmp(object, "udisk") == 0 && strcmp(method, "set_state") == 0) {
        blobmsg_add_u32(&b, "mount", atoi(argv[2]));
        blobmsg_add_string(&b, "path", argv[3]);
    }
    ret = ubus_lookup_id(ctx, object, &id);
    if (ret)
        return ret;
    return ubus_invoke(ctx, id, method, b.head, receive_call_result_data, NULL, 1000);
}

int main(int argc, char **argv)
{
    const char *progname, *ubus_socket = NULL;
    struct ubus_context *ctx;
    int ret, ch;

    progname = argv[0];
    while ((ch = getopt(argc, argv, "s:S")) != -1) {
        switch (ch) {
        case 's':
            ubus_socket = optarg;
            break;
        case 'S':
            simple_output = true;
            break;
        default:
            return usage(progname);
        }
    }
    argc -= optind;
    argv += optind;
    if (argc < 1)
        return usage(progname);

    ctx = ubus_connect(ubus_socket);
    if (!ctx) {
        if (!simple_output)
            fprintf(stderr, "Failed to connect to ubus\n");
        return -1;
    }
    ret = call(ctx, argc, argv);
    if (ret > 0 && !simple_output)
        fprintf(stderr, "Command failed: %s\n", ubus_strerror(ret));
    else if (ret == -2)
        usage(progname);
    ubus_free(ctx);
    return ret;
}
