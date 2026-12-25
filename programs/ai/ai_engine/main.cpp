/* ai_engine of stock 1.1.8.0, 0x49978-0x4c89c: the options, one check, and the table of what it found. All names were chosen here. GPLv3. */
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "ai_mode.h"
#include "cflags/cflags.h"
#include "detector.h"
#include "util/signal_util.h"

#include <iostream>
#include <nlohmann/json.hpp>

DEFINE_bool(debug, 0, "debug mode switch")
DEFINE_int32(cam_type, 0, "0 means main camera, 1 means sub camera")
DEFINE_int32(mode, 0, "0 means fault, 1 means foreign objects, 2 means warp objects, 3 means blob objects, 4 means zwjc objects, 5 means waste objects, 6 means cuo objects, 7 means plate_missing objects")
DEFINE_string(user_data_dir, "/usr/data", "default base path = /usr/data")
DEFINE_string(gcode_path, "", "valid mode=blob, default gcode_path = ''")
DEFINE_double(z_height, 0.0, "valid mode=blob, default z_height = 0.0")
DEFINE_int32(current_layer, 0, "current layer number for data tracker")
DEFINE_string(print_id, "", "print id")
DEFINE_string(gcode_print_id, "", "gcode print id")
DEFINE_string(cloud_print_task_id, "", "cloud print task id")

int detect(int camera, int mode, Results* results, int* count, char* output)
{
    int ret = 0;
    Detector detector(FLAGS_user_data_dir);
    ret = detector.detect(camera, mode, results, count, output);
    return ret;
}

bool is_number(const char* text)
{
    char* end;
    strtol(text, &end, 10);
    return *end == '\0';
}

void print_usage(const char* program)
{
    printf("\nUsage: %s <cam_type> <mode> [--debug --user_data_dir=? --gcode_path=? --z_height=? --current_layer=? --print_id=? --gcode_print_id=? --cloud_print_task_id=?]\n\n", program);
    printf("cam_type:\n");
    printf("  0 - Main camera\n");
    printf("  1 - Sub camera\n\n");
    printf("mode:\n");
    printf("  0 - Fault\n");
    printf("  1 - foreign objects\n");
    printf("  2 - warp objects\n");
    printf("  3 - blob objects\n");
    printf("  4 - zwjc objects\n");
    printf("  5 - waste objects\n");
    printf("  6 - cuo objects\n");
    printf("  7 - plate_missing objects\n\n");
    printf("--debug/--nodebug: debug mode switch\n");
    printf("--user_data_dir: [default /usr/data]\n");
    printf("--gcode_path: valid mode=blob, Path to the G-code file\n");
    printf("--z_height: valid mode=blob, The Z height value\n");
    printf("--current_layer: current layer number [default 0]\n");
    printf("--print_id: print id\n");
    printf("--gcode_print_id: gcode print id\n");
    printf("--cloud_print_task_id: cloud print task id\n");
}

int main(int argc, char** argv)
{
    int camera;
    int mode;
    int i;
    int parsed;
    char usage[300];
    Results results[10];
    char output[256];
    int count;
    char params[2][100];
    util::handle_signals();
    if (argc > 2 && is_number(argv[1]) && is_number(argv[2])) {
        sprintf(params[0], "--cam_type=%s", argv[1]);
        argv[1] = params[0];
        sprintf(params[1], "--mode=%s", argv[2]);
        argv[2] = params[1];
    } else {
        printf("input params error!\n");
        print_usage(argv[0]);
        return -1;
    }
    sprintf(usage, "Usage : %s <cam_type> <mode> [--debug --user_data_dir=? --gcode_path=? --z_height=? --current_layer=? --print_id=? --gcode_print_id=? --cloud_print_task_id=?]", argv[0]);
    cflags_set_usage(usage);
    parsed = cflags_parse(&argc, argv, 1);
    if (parsed < 0) {
        printf("Parsing failed\n");
        return 0;
    }
    printf("cam_type=%d\n", FLAGS_cam_type);
    printf("mode=%d\n", FLAGS_mode);
    printf("debug=%d\n", FLAGS_debug);
    printf("user_data_dir=%s\n", FLAGS_user_data_dir);
    printf("gcode_path=%s\n", FLAGS_gcode_path);
    printf("z_height=%f\n", FLAGS_z_height);
    printf("current_layer=%d\n", FLAGS_current_layer);
    printf("print_id=%s\n", FLAGS_print_id);
    printf("gcode_print_id=%s\n", FLAGS_gcode_print_id);
    printf("cloud_print_task_id=%s\n", FLAGS_cloud_print_task_id);
    memset(results, 0, sizeof(results));
    memset(output, 0, 255);
    camera = 0;
    mode = 0;
    camera = FLAGS_cam_type;
    if (camera < 0 || camera > 1)
        camera = 0;
    mode = FLAGS_mode;
    if (mode < 0 || mode > 7)
        mode = 0;
    if (detect(camera, mode, results, &count, output) < 0)
        return -1;
    printf("output = %s\n", output);
    printf("ai detection completed, cnt = %d\n", count);
    printf("num / re_label / re_prob / re_obj_rect_x / re_obj_rect_y / re_obj_rect_width / re_obj_rect_height\n");
    for (i = 0; i < count; i++) {
        printf("%d\t%d\t%f\t%f\t%f\t%f\t%f\n", i, results[i].re_label, results[i].re_prob, results[i].re_obj_rect_x, results[i].re_obj_rect_y,
            results[i].re_obj_rect_width, results[i].re_obj_rect_height);
    }
    return 0;
}
