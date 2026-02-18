#ifndef __SEMAPHORES_H__
#define __SEMAPHORES_H__

#ifndef __APPLE__
// Union per i semafori
union semun {
    int val;
    struct semid_ds *buf;
    unsigned short *array;
};
#endif // __APPLE__

// Enum per errori dei semafori
typedef enum {
    SEM_SUCCESS = 0,
    SEM_TIMEOUT_ERR,
    SEM_RANGE_ERR,
    SEM_MALLOC_ERR,
    SEM_ZERO_VAL_ERR,
    SEM_INT_ERR,
    SEM_NOTINIT_ERR,
    SEM_GENERIC_ERR
} semerr_t;

// Funzioni per la gestione semplificata dei semafori
int sem_create(int n, const char *key_path, char key_id);
int sem_get(const char *key_path, char key_id);
semerr_t sem_wait_zero(int id, int i, int timeout_s);
semerr_t sem_set_value(int id, int i, int val);
semerr_t sem_set_all(int id, int num, int val);
semerr_t sem_lock(int id, int i);
semerr_t sem_lock_nowait(int id, int i);
semerr_t sem_release(int id, int i);
semerr_t sem_check_zero_release_by(int id, int i, int val);
semerr_t sem_get_value(int id, int i, int *value);
semerr_t sem_destroy(int id);

#endif // __SEMAPHORES_H__
