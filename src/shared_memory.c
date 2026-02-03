#include <ipc/shared_memory.h>

#include <ipc/semaphores.h>

#include <stddef.h>
#include <string.h>

#include <sys/shm.h>
#include <sys/sem.h>

shmerr_t shmem_create(size_t n, size_t size, const char *key_path, char key_id, shmem_seg *shm) {
    if(n == 0 || size == 0 || !key_path || !shm) {
        return SHM_GENERIC_ERR;
    }

    key_t shmem_key = ftok(key_path, key_id);
    if(shmem_key == -1) {
        return SHM_KEYGEN_ERR;
    }

    shm->id = shmget(shmem_key, n * size, IPC_CREAT | IPC_EXCL | 0660);
    if(shm->id == -1) {
        return SHM_CREATE_ERR;
    }

    shm->id_sem = sem_create(1, key_path, key_id + 100);
    if(shm->id_sem == -1) {
        shmctl(shm->id, IPC_RMID, NULL);
        return SHM_SEM_CREATE_ERR;
    }

    if(sem_set_value(shm->id_sem, 0, 1) != SEM_SUCCESS) {
        shmctl(shm->id, IPC_RMID, NULL);
        sem_destroy(shm->id_sem);
        return SHM_SEM_SET_VAL_ERR;
    }

    shm->segment = shmat(shm->id, NULL, 0);
    if(shm->segment == (void *)-1) {
        shmctl(shm->id, IPC_RMID, NULL);
        sem_destroy(shm->id_sem);
        return SHM_ATTACH_ERR;
    }

    shm->size = n * size;

    memset(shm->segment, 0, n * size);

    return SHM_SUCCESS;
}

shmerr_t shmem_destroy(shmem_seg *shm) {
    if(!shm) {
        return SHM_GENERIC_ERR;
    }

    shmerr_t shm_err = SHM_SUCCESS;
    if(shmdt(shm->segment) == -1) {
        shm_err = SHM_DETACH_ERR;
    }

    if(sem_destroy(shm->id_sem) != SEM_SUCCESS) {
        shm_err = SHM_SEM_DESTROY_ERR;
    }

    if(shmctl(shm->id, IPC_RMID, NULL) == -1) {
        shm_err = SHM_DESTROY_ERR;
    }

    return shm_err;
}

shmerr_t shmem_get(const char *key_path, char key_id, shmem_seg *shm) {
    if(!key_path || !shm) {
        return SHM_GENERIC_ERR;
    }

    key_t shmem_key = ftok(key_path, key_id);
    if(shmem_key == -1) {
        return SHM_KEYGEN_ERR;
    }

    shm->id = shmget(shmem_key, 1, 0);
    if(shm->id == -1) {
        return SHM_CREATE_ERR;
    }

    shm->id_sem = sem_get(key_path, key_id + 100);
    if(shm->id_sem == -1) {
        return SHM_SEM_GET_ERR;
    }

    shm->segment = shmat(shm->id, NULL, 0);
    if(shm->segment == (void *)-1) {
        return SHM_ATTACH_ERR;
    }

    struct shmid_ds buf;
    if(shmctl(shm->id, IPC_STAT, &buf) == -1) {
        return SHM_GET_INFO_ERR;
    }

    shm->size = buf.shm_segsz;

    return SHM_SUCCESS;
}

shmerr_t shmem_get_ro(const char *key_path, char key_id, shmem_seg *shm) {
    if(!key_path || !shm) {
        return SHM_GENERIC_ERR;
    }

    key_t shmem_key = ftok(key_path, key_id);
    if(shmem_key == -1) {
        return SHM_KEYGEN_ERR;
    }

    shm->id = shmget(shmem_key, 1, SHM_RDONLY);
    if(shm->id == -1) {
        return SHM_CREATE_ERR;
    }

    shm->id_sem = sem_get(key_path, key_id + 100);
    if(shm->id_sem == -1) {
        return SHM_SEM_GET_ERR;
    }

    shm->segment = shmat(shm->id, NULL, 0);
    if(shm->segment == (void *)-1) {
        return SHM_ATTACH_ERR;
    }

    struct shmid_ds buf;
    if(shmctl(shm->id, IPC_STAT, &buf) == -1) {
        return SHM_GET_INFO_ERR;
    }

    shm->size = buf.shm_segsz;

    return SHM_SUCCESS;
}

shmerr_t shmem_read(void *data, shmem_seg *shm) {
    if(!data || !shm) {
        return SHM_GENERIC_ERR;
    }

    switch(sem_lock(shm->id_sem, 0)) {
        case SEM_SUCCESS:
            break;
        case SEM_INT_ERR:
            return SHM_SEM_INT_ERR;
        default:
            return SHM_LOCK_ERR;
    }

    if(!memcpy(data, shm->segment, shm->size)) {
        return SHM_READ_ERR;
    }

    if(sem_release(shm->id_sem, 0) != SEM_SUCCESS) {
        return SHM_RELEASE_ERR;
    }

    return SHM_SUCCESS;
}

shmerr_t shmem_write(const void *data, shmem_seg *shm) {
    if(!data || !shm) {
        return SHM_GENERIC_ERR;
    }

    switch(sem_lock(shm->id_sem, 0)) {
        case SEM_SUCCESS:
            break;
        case SEM_INT_ERR:
            return SHM_SEM_INT_ERR;
        default:
            return SHM_LOCK_ERR;
    }

    if(!memcpy(shm->segment, data, shm->size)) {
        return SHM_WRITE_ERR;
    }

    if(sem_release(shm->id_sem, 0) != SEM_SUCCESS) {
        return SHM_RELEASE_ERR;
    }

    return SHM_SUCCESS;
}

shmerr_t shmem_read_lock(void *data, shmem_seg *shm) {
    if(!data || !shm) {
        return SHM_GENERIC_ERR;
    }

    switch(sem_lock(shm->id_sem, 0)) {
        case SEM_SUCCESS:
            break;
        case SEM_INT_ERR:
            return SHM_SEM_INT_ERR;
        default:
            return SHM_LOCK_ERR;
    }

    if(!memcpy(data, shm->segment, shm->size)) {
        return SHM_READ_ERR;
    }

    return SHM_SUCCESS;
}

shmerr_t shmem_write_release(const void *data, shmem_seg *shm) {
    if(!data || !shm) {
        return SHM_GENERIC_ERR;
    }

    if(!memcpy(shm->segment, data, shm->size)) {
        return SHM_WRITE_ERR;
    }

    if(sem_release(shm->id_sem, 0) != SEM_SUCCESS) {
        return SHM_RELEASE_ERR;
    }

    return SHM_SUCCESS;
}

shmerr_t shmem_read_raw(uint8_t *byte, size_t offset, shmem_seg *shm) {
    if(!byte || !shm) {
        return SHM_GENERIC_ERR;
    }

    if(offset >= shm->size) {
        return SHM_SIZE_ERR;
    }

    if(!memcpy(byte, (uint8_t *)shm->segment + offset, sizeof(uint8_t))) {
        return SHM_READ_ERR;
    }

    return SHM_SUCCESS;
}

shmerr_t shmem_write_raw(uint8_t byte, size_t offset, shmem_seg *shm) {
    if(!shm) {
        return SHM_GENERIC_ERR;
    }

    if(offset >= shm->size) {
        return SHM_SIZE_ERR;
    }

    if(!memcpy((uint8_t *)shm->segment + offset, &byte, sizeof(uint8_t))) {
        return SHM_WRITE_ERR;
    }

    return SHM_SUCCESS;
}
