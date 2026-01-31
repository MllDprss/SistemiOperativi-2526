#ifndef __SHARED_MEMORY_H__
#define __SHARED_MEMORY_H__

#include <stddef.h>

// Segmento di memoria condivisa con semaforo di controllo
typedef struct {
    int id;
    void *segment;
    size_t size;
    int id_sem;
} shmem_seg;

// Enum per gli errori dei segmenti di memoria
typedef enum {
    SHM_SUCCESS = 0,
    SHM_CREATE_ERR,
    SHM_KEYGEN_ERR,
    SHM_GET_INFO_ERR,
    SHM_DESTROY_ERR,
    SHM_SEM_CREATE_ERR,
    SHM_SEM_GET_ERR,
    SHM_SEM_SET_VAL_ERR,
    SHM_SEM_INT_ERR,
    SHM_SEM_DESTROY_ERR,
    SHM_ATTACH_ERR,
    SHM_DETACH_ERR,
    SHM_SIZE_ERR,
    SHM_LOCK_ERR,
    SHM_RELEASE_ERR,
    SHM_WRITE_ERR,
    SHM_READ_ERR,
    SHM_GENERIC_ERR
} shmerr_t;

shmerr_t shmem_create(size_t n, size_t size, const char *key_path, char key_id, shmem_seg *shm);
shmerr_t shmem_get(const char *key_path, char key_id, shmem_seg *shm);
shmerr_t shmem_get_ro(const char *key_path, char key_id, shmem_seg *shm);
shmerr_t shmem_write(const void *data, size_t n, size_t size, shmem_seg *shm);
shmerr_t shmem_read(void *data, size_t n, size_t size, shmem_seg *shm);
shmerr_t shmem_write_release(const void *data, size_t n, size_t size, shmem_seg *shm);
shmerr_t shmem_read_lock(void *data, size_t n, size_t size, shmem_seg *shm);
shmerr_t shmem_destroy(shmem_seg *shm);

#endif // __SHARED_MEMORY_H__
