/* ai_engine of stock 1.1.8.0, 0x7dcdc-0x7ec38: command line options in C, with the names of gflags. GPLv3. */
#pragma once

#include <stdint.h>

// Command line flags with the names of gflags, for C and C++: DEFINE_int32(layer, 0, "...") makes FLAGS_layer and --layer=N.

#ifdef __cplusplus
extern "C" {
#endif

enum cflag_kind { CFLAG_INT32, CFLAG_UINT32, CFLAG_INT64, CFLAG_UINT64, CFLAG_DOUBLE, CFLAG_BOOL, CFLAG_STRING };

void cflags_add(const char* name, const char* help, void* value, enum cflag_kind kind);
void cflags_set_usage(const char* usage);
void cflags_print_arguments(int argc, char** argv);
int cflags_parse(int* argc, char** argv, int remove_flags);

int cflags_validate_int32(const char* name, int (*validator)(const char*, int32_t));
int cflags_validate_uint32(const char* name, int (*validator)(const char*, uint32_t));
int cflags_validate_int64(const char* name, int (*validator)(const char*, int64_t));
int cflags_validate_uint64(const char* name, int (*validator)(const char*, uint64_t));
int cflags_validate_double(const char* name, int (*validator)(const char*, double));
int cflags_validate_string(const char* name, int (*validator)(const char*, const char*));

#ifdef __cplusplus
}
#endif

#define CFLAG_DEFINE(type, kind, name, value, help)                      \
    type FLAGS_##name = value;                                           \
    static void __attribute__((constructor(101))) cflags_add_##name() \
    {                                                                    \
        cflags_add(#name, help, &FLAGS_##name, kind);                    \
    }

#define DEFINE_int32(name, value, help) CFLAG_DEFINE(int32_t, CFLAG_INT32, name, value, help)
#define DEFINE_double(name, value, help) CFLAG_DEFINE(double, CFLAG_DOUBLE, name, value, help)
#define DEFINE_bool(name, value, help) CFLAG_DEFINE(int, CFLAG_BOOL, name, value, help)
#define DEFINE_string(name, value, help) CFLAG_DEFINE(const char*, CFLAG_STRING, name, value, help)

#define DECLARE_int32(name) extern int32_t FLAGS_##name
#define DECLARE_uint32(name) extern uint32_t FLAGS_##name
#define DECLARE_double(name) extern double FLAGS_##name
#define DECLARE_bool(name) extern int FLAGS_##name
#define DECLARE_string(name) extern const char* FLAGS_##name
