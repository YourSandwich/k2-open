/* Memory that the graphics unit can read too. ai_capture 1.1.8.0, 0x16a6c-0x16e60; libai_capture.so, 0x7388-0x777c. After the file of
   the same name in Allwinner's Tina SDK, copyright 2019-2025 Allwinner Technology Co., Ltd. Licence: see docs/origins.md. */
#include "mem_interface.h"

#include <stdio.h>

/* The calls of libuapi.so's allocator that are used here, by their place in its table. */
struct SunxiMemOpsS {
    int (*open)(void);
    void (*close)(void);
    int (*total_size)(void);
    void *(*palloc)(int length);
    void (*pfree)(void *address);
    void (*flush_cache)(void *address, int length);
    void *(*cpu_get_phyaddr)(void *address);
    void *(*cpu_get_viraddr)(void *address);
    void *unknown20[7];
    int (*get_bufferFd)(void *address);
    void *(*get_viraddr_byFd)(int fd);
};
struct SunxiMemOpsS *GetMemAdapterOpsS(void);

static struct SunxiMemOpsS *memops = NULL;

int mem_init(void)
{
    memops = GetMemAdapterOpsS();
    int ret = memops->open();
    if (ret != 0) {
        printf("pico open ION error: %d\n", ret);
        return -1;
    }
    return 0;
}

int mem_exit(void)
{
    if (memops == NULL) {
        printf("pico ION NULL!\n");
        return -1;
    }
    memops->close();
    memops = NULL;
    return 0;
}

void *mem_palloc(int length)
{
    if (memops == NULL) {
        printf("pico ION NULL!\n");
        return NULL;
    }
    return memops->palloc(length);
}

void mem_pfree(void *address, int length)
{
    (void)length;
    if (memops == NULL) {
        printf("pico ION NULL!\n");
        return;
    }
    memops->pfree(address);
}

unsigned long mem_va2pa(void *address)
{
    if (memops == NULL) {
        printf("pico ION NULL!\n");
        return 0;
    }
    return (unsigned long)memops->cpu_get_phyaddr(address);
}

void *mem_pa2va(void *address)
{
    if (memops == NULL) {
        printf("pico ION NULL!\n");
        return NULL;
    }
    return memops->cpu_get_viraddr(address);
}

void *mem_fd2va(int fd)
{
    if (memops == NULL) {
        printf("pico ION NULL!\n");
        return NULL;
    }
    return memops->get_viraddr_byFd(fd);
}

int mem_va2fd(void *address)
{
    if (memops == NULL) {
        printf("pico ION NULL!\n");
        return -1;
    }
    return memops->get_bufferFd(address);
}

void mem_flush_cache(void *address, int length)
{
    if (memops == NULL) {
        printf("pico ION NULL!\n");
        return;
    }
    memops->flush_cache(address, length);
}
