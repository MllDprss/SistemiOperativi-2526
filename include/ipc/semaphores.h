#ifndef __SEMAPHORES_H__
#define __SEMAPHORES_H__

// Enum per codici errori semafori
typedef enum {
    SEM_SUCCESS = 0,
    SEM_RANGE_ERR,
    SEM_MALLOC_ERR,
    SEM_ZERO_VAL_ERR,
    SEM_INT_ERR,
    SEM_NOTINIT_ERR,
    SEM_GENERIC_ERR
} semerr_t;

// Crea un set di n semafori IPC System V utilizzando la chiave specificata
int sem_create(int n, const char *key_path, char key_id);

// Ricava l'id del set di semafori dalla chiave specificata
int sem_get(const char *key_path, char key_id);

/**
 * Attende che il valore del semaforo diventi 0.
 * Se timeout_s < 0 il processo rimane in attesa
 * indefinitamente, altrimenti attende per un massimo
 * numero di secondi specificati.
 */
semerr_t sem_wait_zero(int id, int i, int timeout_s);

// Imposta un preciso valore del semaforo specificato
semerr_t sem_set_value(int id, int i, int val);

// Imposta il valore specificato a tutti i semafori del set
semerr_t sem_set_all(int id, int num, int val);

// Effettua un'operazione di decremento sul semaforo
semerr_t sem_lock(int id, int i);

// Tenta di decrementare il valore del semaforo senza mettersi in attesa
semerr_t sem_lock_nowait(int id, int i);

// Effettua un'operazione di incremento del semaforo
semerr_t sem_release(int id, int i);

// Ottiene il valore corrente del semaforo
semerr_t sem_get_value(int id, int i, int *value);

// Libera la risorsa set di semafori
semerr_t sem_destroy(int id);

#endif // __SEMAPHORES_H__
