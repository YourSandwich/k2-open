/* ai_engine of stock 1.1.8.0, 0x7dcdc-0x7ec38: command line options in C, with the names of gflags. It looks like an open project; none was
   found. The names of the functions were chosen here. GPLv3. */
#include "cflags.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MOST_FLAGS 16

struct cflag {
    const char* name;
    const char* help;
    enum cflag_kind kind;
    void* value;
    union cflag_validator {
        int (*int32)(const char* name, int32_t value);
        int (*uint32)(const char* name, uint32_t value);
        int (*float64)(const char* name, double value);
        int (*string)(const char* name, const char* value);
        void* any;
    } validator;
};

static size_t flag_count = 0;
static const char* usage_text = NULL;
static struct cflag flags[MOST_FLAGS];

void cflags_add(const char* name, const char* help, void* value, enum cflag_kind kind)
{
    if (flag_count == MOST_FLAGS) {
        fprintf(stderr, "Too many cflags specified\n");
        return;
    }
    size_t i = flag_count++;
    flags[i].name = name;
    flags[i].value = value;
    flags[i].help = help;
    flags[i].kind = kind;
}

static void print_help(void)
{
    int i;
    int width = 0;
    const char* name;
    if (usage_text != NULL)
        printf("%s\n", usage_text);
    for (i = 0; i < flag_count; i++) {
        size_t length = strlen(flags[i].name);
        if (flags[i].kind == CFLAG_BOOL)
            length = length * 2 + 5;
        if (length > width)
            width = length;
    }
    width += 5;
    for (i = 0; i < flag_count; i++) {
        char both[80];
        if (flags[i].kind == CFLAG_BOOL) {
            snprintf(both, sizeof(both), "%s/--no%s", flags[i].name, flags[i].name);
            name = both;
        } else {
            name = flags[i].name;
        }
        printf("  --%-*s%s\n", width, name, flags[i].help);
    }
}

void cflags_set_usage(const char* usage)
{
    usage_text = usage;
}

static int matches(struct cflag* flag, const char* name)
{
    if (strcmp(flag->name, name) == 0)
        return 1;
    if (flag->kind == CFLAG_BOOL && strncmp(name, "no", 2) == 0 && strlen(name) > 2 && strcmp(flag->name, name + 2) == 0)
        return 1;
    return 0;
}

// It asks the first flag's validator, whatever flag is meant.
static int is_valid(struct cflag* flag, const char* text)
{
    int valid;
    if (flags->validator.int32 == NULL)
        return 1;
    switch (flag->kind) {
    case CFLAG_INT32:
        valid = flags->validator.int32(flag->name, strtol(text, NULL, 0));
        break;
    case CFLAG_UINT32:
        valid = flags->validator.uint32(flag->name, strtol(text, NULL, 0));
        break;
    case CFLAG_INT64:
        valid = flags->validator.int32(flag->name, strtol(text, NULL, 0));
        break;
    case CFLAG_UINT64:
        valid = flags->validator.uint32(flag->name, strtol(text, NULL, 0));
        break;
    case CFLAG_DOUBLE:
        valid = flags->validator.float64(flag->name, strtod(text, NULL));
        break;
    case CFLAG_STRING:
        valid = flags->validator.string(flag->name, text);
        break;
    case CFLAG_BOOL:
        valid = 1;
        break;
    }
    return valid;
}

void cflags_print_arguments(int argc, char** argv)
{
    int i;
    printf("\n=== Command Line Arguments ===\n");
    printf("argc: %d\n", argc);
    for (i = 0; i < argc; i++)
        printf("  argv[%d]: \"%s\"\n", i, argv[i]);
    printf("=============================\n\n");
}

int cflags_parse(int* argc, char** argv, int remove_flags)
{
    char* argument;
    int i;
    int j;
    char* value;
    int count = *argc;
    int kept = 1;
    if (!remove_flags) {
        fprintf(stderr, "remove_flags = 0 not yet supported\n");
        return -1;
    }
    for (i = 1; i < count; i++) {
        kept = i;
        argument = argv[i];
        if (*argument == '-') {
            argument++;
            if (*argument == '-')
                argument++;
            *argc = *argc - 1;
            char* name = malloc(strlen(argument) + 1);
            strcpy(name, argument);
            value = strchr(name, '=');
            if (value != NULL) {
                *value = '\0';
                value++;
            }
            if (strcmp(name, "help") == 0) {
                print_help();
                return 0;
            }
            for (j = 0; j < flag_count; j++) {
                if (matches(&flags[j], name)) {
                    switch (flags[j].kind) {
                    case CFLAG_INT32:
                    case CFLAG_UINT32:
                    case CFLAG_INT64:
                    case CFLAG_UINT64:
                    case CFLAG_DOUBLE:
                    case CFLAG_STRING:
                        if (value == NULL) {
                            printf("Missing value for parameter %s\n", name);
                            print_help();
                            return -1;
                        }
                        break;
                    case CFLAG_BOOL:
                        if (value != NULL) {
                            fprintf(stderr, "Value specified for boolean flag %s\n", name);
                            print_help();
                            return -1;
                        }
                    }
                    if (!is_valid(&flags[j], value)) {
                        printf("Failed validation of new value %s for flag %s\n", value, flags[j].name);
                        return -1;
                    }
                    switch (flags[j].kind) {
                    case CFLAG_INT32:
                        *(int32_t*)flags[j].value = strtol(value, NULL, 0);
                        break;
                    case CFLAG_UINT32:
                        *(uint32_t*)flags[j].value = strtol(value, NULL, 0);
                        break;
                    case CFLAG_INT64:
                        *(int64_t*)flags[j].value = strtol(value, NULL, 0);
                        break;
                    case CFLAG_UINT64:
                        *(uint64_t*)flags[j].value = strtol(value, NULL, 0);
                        break;
                    case CFLAG_DOUBLE:
                        *(double*)flags[j].value = strtod(value, NULL);
                        break;
                    case CFLAG_STRING:
                        *(char**)flags[j].value = malloc(strlen(value));
                        strcpy(*(char**)flags[j].value, value);
                        break;
                    case CFLAG_BOOL:
                        if (strncmp(name, "no", 2) == 0)
                            *(int*)flags[j].value = 0;
                        else
                            *(int*)flags[j].value = 1;
                        break;
                    default:
                        fprintf(stderr, "Unknown type for flag %s\n", name);
                        break;
                    }
                    free(name);
                }
            }
            if (j != flag_count) {
                fprintf(stderr, "Unknown flag %s\n", argument);
                print_help();
                return -1;
            }
        } else {
            argv[kept++] = argument;
        }
    }
    *argc = count;
    return 0;
}

static int set_validator(const char* name, void* validator)
{
    int i;
    for (i = 0; i < flag_count; i++) {
        if (strcmp(flags[i].name, name) == 0)
            flags[i].validator.any = validator;
    }
    return 0;
}

int cflags_validate_int32(const char* name, int (*validator)(const char*, int32_t))
{
    return set_validator(name, validator);
}

int cflags_validate_uint32(const char* name, int (*validator)(const char*, uint32_t))
{
    return set_validator(name, validator);
}

int cflags_validate_int64(const char* name, int (*validator)(const char*, int64_t))
{
    return set_validator(name, validator);
}

int cflags_validate_uint64(const char* name, int (*validator)(const char*, uint64_t))
{
    return set_validator(name, validator);
}

int cflags_validate_double(const char* name, int (*validator)(const char*, double))
{
    return set_validator(name, validator);
}

int cflags_validate_string(const char* name, int (*validator)(const char*, const char*))
{
    return set_validator(name, validator);
}
