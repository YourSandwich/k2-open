/* What uploadFile.cpp uses of Alibaba Cloud's OSS C SDK 3.10.0 (Apache-2.0) and of APR 1.7.0 (Apache-2.0). */
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct apr_pool_t apr_pool_t;
typedef struct apr_table_t apr_table_t;
int apr_pool_create_ex(apr_pool_t **pool, apr_pool_t *parent, void *abortFunction, void *allocator);
void apr_pool_destroy(apr_pool_t *pool);
char *apr_psprintf(apr_pool_t *pool, const char *format, ...);
char *apr_pstrdup(apr_pool_t *pool, const char *text);
apr_table_t *apr_table_make(apr_pool_t *pool, int elements);
const char *apr_table_get(const apr_table_t *table, const char *key);

typedef struct {
    int len;
    char *data;
} aos_string_t;
typedef struct aos_list_s aos_list_t;
struct aos_list_s {
    aos_list_t *next, *prev;
};
typedef struct {
    int code;
    char *error_code;
    char *error_msg;
    char *req_id;
} aos_status_t;
typedef struct {
    aos_string_t endpoint;
    aos_string_t access_key_id;
    aos_string_t access_key_secret;
    aos_string_t sts_token;
    int is_cname;
} oss_config_t;
typedef struct {
    oss_config_t *config;
    void *ctl;
    apr_pool_t *pool;
} oss_request_options_t;
typedef struct {
    aos_string_t filename;
    int64_t file_pos;
    int64_t file_last;
} oss_upload_file_t;
typedef struct {
    aos_list_t node;
    aos_string_t part_number;
    aos_string_t etag;
} oss_complete_part_content_t;

#define aos_status_is_ok(s) ((s)->code / 100 == 2)
#define aos_list_init(head)    \
    do {                       \
        (head)->next = (head); \
        (head)->prev = (head); \
    } while (0)
#define aos_str_set(str, text)      \
    (str)->len = strlen(text);      \
    (str)->data = (char *)(text);
#define aos_str_null(str) \
    (str)->len = 0;       \
    (str)->data = NULL

static inline void aos_list_add_tail(aos_list_t *list, aos_list_t *head)
{
    aos_list_t *prev = head->prev;
    head->prev = list;
    list->next = head;
    list->prev = prev;
    prev->next = list;
}

int aos_http_io_initialize(const char *userAgent, int flags);
void aos_http_io_deinitialize(void);
void *aos_http_controller_create(apr_pool_t *pool, int owner);
oss_request_options_t *oss_request_options_create(apr_pool_t *pool);
oss_config_t *oss_config_create(apr_pool_t *pool);
oss_upload_file_t *oss_create_upload_file(apr_pool_t *pool);
oss_complete_part_content_t *oss_create_complete_part_content(apr_pool_t *pool);
aos_status_t *oss_init_multipart_upload(const oss_request_options_t *options, const aos_string_t *bucket, const aos_string_t *object,
                                        aos_string_t *uploadId, apr_table_t *headers, apr_table_t **answerHeaders);
aos_status_t *oss_upload_part_from_file(const oss_request_options_t *options, const aos_string_t *bucket, const aos_string_t *object,
                                        const aos_string_t *uploadId, int part, oss_upload_file_t *file, apr_table_t **answerHeaders);
aos_status_t *oss_abort_multipart_upload(const oss_request_options_t *options, const aos_string_t *bucket, const aos_string_t *object,
                                         aos_string_t *uploadId, apr_table_t **answerHeaders);
aos_status_t *oss_complete_multipart_upload(const oss_request_options_t *options, const aos_string_t *bucket, const aos_string_t *object,
                                            const aos_string_t *uploadId, aos_list_t *parts, apr_table_t *headers, apr_table_t **answerHeaders);

#ifdef __cplusplus
}
#endif
