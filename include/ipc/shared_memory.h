#ifndef __SHARED_MEMORY_H__
#define __SHARED_MEMORY_H__

#include <stddef.h>
#include <stdint.h>

// Segmento di memoria condivisa con semaforo mutex
typedef struct {
    int id;
    void *segment;
    size_t size;
    int id_sem;
} shmem_seg;

// Enum codici errori segmenti di memoria condivisa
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
    SHM_LOCK_ERR,
    SHM_RELEASE_ERR,
    SHM_WRITE_ERR,
    SHM_READ_ERR,
    SHM_NOTINIT_ERR,
    SHM_GENERIC_ERR
} shmerr_t;

// Costante utile per inizializzare un segmento di memoria vuoto
#define EMPTY_SHMEM_SEG ((shmem_seg){-1, (void *)-1, 0, -1})

/**
 * Crea un segmento di memoria condivisa IPC System V utilizzando la chiave specificata.
 * L'id del mutex interno e' ricavato aggiungendo 100 al campo key_id specificato. 
 */
shmerr_t shmem_create(size_t n, size_t size, const char *key_path, char key_id, shmem_seg *shm);

// Ricava il segmento di memoria dalla chiave specificata
shmerr_t shmem_get(const char *key_path, char key_id, shmem_seg *shm);

// Ricava il segmento di memoria dalla chiave specificata (modalita' sola lettura)
shmerr_t shmem_get_ro(const char *key_path, char key_id, shmem_seg *shm);

// Scrive data nel segmento di memoria (accesso protetto da mutex)
shmerr_t shmem_write(const void *data, shmem_seg *shm);

// Legge data dal segmento di memoria (accesso protetto da mutex)
shmerr_t shmem_read(void *data, shmem_seg *shm);

// Scrive data nel segmento di memoria e rilascia il mutex senza prima bloccarlo
shmerr_t shmem_write_release(const void *data, shmem_seg *shm);

// Riserva il mutex senza rilasciarlo dopo, e legge data dal segmento di memoria
shmerr_t shmem_read_lock(void *data, shmem_seg *shm);

// Libera la risorsa segmento di memoria condivisa
shmerr_t shmem_destroy(shmem_seg *shm);

#endif // __SHARED_MEMORY_H__
