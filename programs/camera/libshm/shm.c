/* libshm.so 1.1.8.0, 0xaf4-0x11cc: a named block of shared memory with its semaphore, for the camera programs. GPLv3. */
#include "shm.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

int shm_alloc(const char *name, unsigned int size, void **addr, int *shm_fd)
{
    int fd = shm_open(name, O_RDWR | O_CREAT, 0666);
    if (fd < 0) {
        printf("shm_open failed!\n");
        goto end;
    }

    ftruncate(fd, size);
    *addr = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (*addr == MAP_FAILED) {
        printf("mmap failed, errno str:%s\n", strerror(errno));
        goto unlink;
    }
    *shm_fd = fd;
    return 0;

unlink:
    if (fd >= 0) {
        shm_unlink(name);
    }
end:
    *addr = NULL;
    *shm_fd = -1;
    return -1;
}

int shm_release(const char *name, void *addr, unsigned int size)
{
    if (addr != NULL) {
        munmap(addr, size);
        addr = NULL;
    }
    if (name != NULL) {
        shm_unlink(name);
    }
    return 0;
}

sem_t *sem_alloc(const char *name)
{
    sem_t *sem = sem_open(name, O_CREAT, 0666, 1);
    if (sem == SEM_FAILED) {
        printf("sem_open failed\n");
        return NULL;
    }
    return sem;
}

int sem_release(const char *name, sem_t *sem)
{
    if (sem != NULL) {
        sem_close(sem);
        sem = NULL;
    }
    if (name != NULL) {
        sem_unlink(name);
    }
    return 0;
}

ipc_shm_t *ipc_shm_alloc(const char *name, unsigned int size)
{
    char sem_name[256];
    memset(sem_name, 0, sizeof(sem_name) - 1);
    int ret = 0;
    ipc_shm_t *shm = malloc(sizeof(ipc_shm_t));
    if (shm == NULL) {
        printf("shm malloc failed!\n");
        return NULL;
    }

    shm->shm_name = strdup(name);
    sprintf(sem_name, "/%s", name);
    shm->sem_name = strdup(sem_name);
    ret = shm_alloc(shm->shm_name, size, &shm->shm_addr, &shm->shm_fd);
    if (ret < 0) {
        goto end;
    }
    shm->shm_size = size;
    shm->sem = sem_alloc(shm->sem_name);
    if (shm->sem == NULL) {
        goto release;
    }
    return shm;

release:
    shm_release(shm->shm_name, shm->shm_addr, size);
end:
    if (shm->shm_name != NULL) {
        free(shm->shm_name);
        shm->shm_name = NULL;
    }
    if (shm->sem_name != NULL) {
        free(shm->sem_name);
        shm->sem_name = NULL;
    }
    return NULL;
}

int ipc_shm_release(ipc_shm_t *shm)
{
    sem_release(shm->sem_name, shm->sem);
    shm_release(shm->shm_name, shm->shm_addr, shm->shm_size);
    free(shm);
    shm = NULL;
    return 0;
}

int ipc_shm_release_part(ipc_shm_t *shm)
{
    sem_release(NULL, shm->sem);
    shm_release(NULL, shm->shm_addr, shm->shm_size);
    free(shm);
    shm = NULL;
    return 0;
}

int ipc_write_data(ipc_shm_t *shm, const void *data, unsigned int length)
{
    if (shm == NULL || shm->shm_addr == NULL || shm->sem == NULL) {
        printf("invalid params\n");
        return -1;
    }
    if (sem_wait(shm->sem) < 0) {
        printf("ipc_write_data fail\n!");
        return -1;
    }
    if (length > (unsigned int)shm->shm_size) {
        printf("write len is too large\n");
        length = shm->shm_size;
    }
    memcpy(shm->shm_addr, data, length);
    sem_post(shm->sem);
    return 0;
}

int ipc_read_data(ipc_shm_t *shm, void *data, unsigned int length)
{
    if (shm == NULL || shm->shm_addr == NULL || shm->sem == NULL) {
        printf("invalid params\n");
        return -1;
    }
    if (sem_wait(shm->sem) < 0) {
        printf("ipc_read_data fail\n!");
        return -1;
    }
    if (length > (unsigned int)shm->shm_size) {
        printf("read len is too large\n");
        length = shm->shm_size;
    }
    memcpy(data, shm->shm_addr, length);
    sem_post(shm->sem);
    return 0;
}
