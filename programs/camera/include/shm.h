/* The shared memory that Creality's camera programs hand pictures over in: one block with a semaphore of the same name. The functions
   are libshm.so's. GPLv3. */
#ifndef SHM_H
#define SHM_H

#include <semaphore.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    char *shm_name;
    int shm_fd;
    int shm_size;
    void *shm_addr;
    sem_t *sem;
    char *sem_name; /* "/<shm_name>" */
} ipc_shm_t;

int shm_alloc(const char *name, unsigned int size, void **addr, int *shm_fd);
int shm_release(const char *name, void *addr, unsigned int size);
sem_t *sem_alloc(const char *name);
int sem_release(const char *name, sem_t *sem);

ipc_shm_t *ipc_shm_alloc(const char *name, unsigned int size); /* makes the block or opens the one that is there */
int ipc_shm_release(ipc_shm_t *shm);                           /* removes it for everybody */
int ipc_shm_release_part(ipc_shm_t *shm);                      /* lets go of it, it stays for the others */
int ipc_write_data(ipc_shm_t *shm, const void *data, unsigned int length);
int ipc_read_data(ipc_shm_t *shm, void *data, unsigned int length);

#ifdef __cplusplus
}
#endif

#endif
