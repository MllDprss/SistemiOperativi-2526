#include "utility.h"

static void void_handler(int sig) {
    (void)sig;
}

int string_to_int(const char *s, int *i) {
    char *endptr;

    *i = (int)strtol(s, &endptr, 10);

    // Controllo che il valore del parametro sia valido (non: xyz, xyz123, 123xyz)
    if(endptr == s || (*endptr != '\0' && *endptr != '\n')) {
        return 0;
    }

    return 1;
}

int string_to_real(const char *s, double *d) {
    char *endptr;

    *d = strtod(s, &endptr);

    // Controllo che il valore del parametro sia valido (non: xyz, xyz123, 123xyz)
    if(endptr == s || (*endptr != '\0' && *endptr != '\n')) {
        return 0;
    }

    return 1;
}

void inizializzazione_statistiche(Statistiche *stat){
    stat->num_utenti_serviti_tot = 0;
    stat->num_utenti_non_serviti_tot = 0;
    stat->num_utenti_serviti_avg_day = 0;
    stat->num_utenti_non_serviti_avg_day = 0;

    stat->num_piatti_tot = 0;
    stat->num_primi_piatti_tot = 0;
    stat->num_secondi_piatti_tot = 0;
    stat->num_dolci_tot = 0;

    stat->num_piatti_avanzati_tot = 0;
    stat->num_primi_piatti_avanzati_tot = 0;
    stat->num_secondi_piatti_avanzati_tot = 0;
    stat->num_dolci_avanzati_tot = 0;

    stat->num_piatti_avg_day = 0;
    stat->num_primi_piatti_avg_day = 0;
    stat->num_secondi_piatti_avg_day = 0;
    stat->num_dolci_avg_day = 0;

    stat->num_piatti_avanzati_avg_day = 0;
    stat->num_primi_piatti_avanzati_avg_day = 0;
    stat->num_secondi_piatti_avanzati_avg_day = 0;
    stat->num_dolci_avanzati_avg_day = 0;

    stat->tempo_attesa_medio_tot = 0.0;
    stat->tempo_attesa_medio_primi_tot = 0.0;
    stat->tempo_attesa_medio_secondi_tot = 0.0;
    stat->tempo_attesa_medio_dolci_tot = 0.0;

    stat->tempo_attesa_medio_avg_day = 0.0;
    stat->tempo_attesa_medio_primi_avg_day = 0.0;
    stat->tempo_attesa_medio_secondi_avg_day = 0.0;
    stat->tempo_attesa_medio_dolci_avg_day = 0.0;

    stat->num_operatori_attivi_day = 0;
    stat->num_operatori_attivi_tot = 0;

    stat->num_pause_day = 0;
    stat->num_pause_tot = 0;

    stat->incasso_day = 0.0;
    stat->incasso_tot = 0.0;
    stat->incasso_day_avg = 0.0;
};

/*void aggiornamento_statistiche(struct Statistiche *stat){
    //calcolo delle statistiche avg
    //calcolo delle statistiche tot
};*/

void azzeramento_statistiche_giornaliere(Statistiche *stat){
    stat->num_utenti_serviti_avg_day = 0;
    stat->num_utenti_non_serviti_avg_day = 0;

    stat->num_piatti_avg_day = 0;
    stat->num_primi_piatti_avg_day = 0;
    stat->num_secondi_piatti_avg_day = 0;
    stat->num_dolci_avg_day = 0;

    stat->num_piatti_avanzati_avg_day = 0;
    stat->num_primi_piatti_avanzati_avg_day = 0;
    stat->num_secondi_piatti_avanzati_avg_day = 0;
    stat->num_dolci_avanzati_avg_day = 0;

    stat->tempo_attesa_medio_avg_day = 0.0;
    stat->tempo_attesa_medio_primi_avg_day = 0.0;
    stat->tempo_attesa_medio_secondi_avg_day = 0.0;
    stat->tempo_attesa_medio_dolci_avg_day = 0.0;

    stat->num_operatori_attivi_day = 0;
    
    stat->num_pause_day = 0;

    stat->incasso_day = 0.0;
};

void stampa_statistiche(Statistiche *stat, FILE *file_stat){
    fprintf(file_stat, "----- STATISTICHE TOTALI -----\n");
    fprintf(file_stat, "Numero utenti serviti totali: %d\n", stat->num_utenti_serviti_tot);
    fprintf(file_stat, "Numero utenti non serviti totali: %d\n", stat->num_utenti_non_serviti_tot);
    fprintf(file_stat, "Numero utenti serviti medi giornalieri: %d\n", stat->num_utenti_serviti_avg_day);
    fprintf(file_stat, "Numero utenti non serviti medi giornalieri: %d\n", stat->num_utenti_non_serviti_avg_day);

    fprintf(file_stat, "Numero piatti totali: %d\n", stat->num_piatti_tot);
    fprintf(file_stat, "Numero primi piatti totali: %d\n", stat->num_primi_piatti_tot);
    fprintf(file_stat, "Numero secondi piatti totali: %d\n", stat->num_secondi_piatti_tot);
    fprintf(file_stat, "Numero dolci totali: %d\n", stat->num_dolci_tot);

    fprintf(file_stat, "Numero piatti avanzati totali: %d\n", stat->num_piatti_avanzati_tot);
    fprintf(file_stat, "Numero primi piatti avanzati totali: %d\n", stat->num_primi_piatti_avanzati_tot);
    fprintf(file_stat, "Numero secondi piatti avanzati totali: %d\n", stat->num_secondi_piatti_avanzati_tot);
    fprintf(file_stat, "Numero dolci avanzati totali: %d\n", stat->num_dolci_avanzati_tot);

    fprintf(file_stat, "Numero piatti medi giornalieri: %d\n", stat->num_piatti_avg_day);
    fprintf(file_stat, "Numero primi piatti medi giornalieri: %d\n", stat->num_primi_piatti_avg_day);
    fprintf(file_stat, "Numero secondi piatti medi giornalieri: %d\n", stat->num_secondi_piatti_avg_day);
    fprintf(file_stat, "Numero dolci medi giornalieri: %d\n", stat->num_dolci_avg_day);

    fprintf(file_stat, "Numero piatti avanzati medi giornalieri: %d\n", stat->num_piatti_avanzati_avg_day);
    fprintf(file_stat, "Numero primi piatti avanzati medi giornalieri: %d\n", stat->num_primi_piatti_avanzati_avg_day);
    fprintf(file_stat, "Numero secondi piatti avanzati medi giornalieri: %d\n", stat->num_secondi_piatti_avanzati_avg_day);
    fprintf(file_stat, "Numero dolci avanzati medi giornalieri: %d\n", stat->num_dolci_avanzati_avg_day);

    fprintf(file_stat, "Tempo di attesa medio totale: %.2f\n", stat->tempo_attesa_medio_tot);
    fprintf(file_stat, "Tempo di attesa medio totale primi: %.2f\n", stat->tempo_attesa_medio_primi_tot);
    fprintf(file_stat, "Tempo di attesa medio totale secondi: %.2f\n", stat->tempo_attesa_medio_secondi_tot);
    fprintf(file_stat, "Tempo di attesa medio totale dolci: %.2f\n", stat->tempo_attesa_medio_dolci_tot);
    
    fprintf(file_stat, "Tempo di attesa medio giornaliero: %.2f\n", stat-> tempo_attesa_medio_avg_day);
    fprintf(file_stat, "Tempo di attesa medio giornaliero primi: %.2f\n", stat-> tempo_attesa_medio_primi_avg_day);
    fprintf(file_stat, "Tempo di attesa medio giornaliero secondi: %.2f\n", stat-> tempo_attesa_medio_secondi_avg_day);
    fprintf(file_stat, "Tempo di attesa medio giornaliero dolci: %.2f\n", stat-> tempo_attesa_medio_dolci_avg_day);

    fprintf(file_stat, "Numero operatori attivi medi giornalieri: %d\n", stat->num_operatori_attivi_day);
    fprintf(file_stat, "Numero operatori attivi totali: %d\n", stat->num_operatori_attivi_tot);

    fprintf(file_stat, "Numero pause medie giornaliere: %d\n", stat->num_pause_day);
    fprintf(file_stat, "Numero pause totali: %d\n", stat->num_pause_tot);

    fprintf(file_stat, "Incasso giornaliero: %.2f\n", stat->incasso_day);
    fprintf(file_stat, "Incasso totale: %.2f\n", stat->incasso_tot);
    fprintf(file_stat, "Incasso medio giornaliero: %.2f\n", stat->incasso_day_avg);
};

int mqueue_create(const char *key_path, char key_id) {
    if(!key_path) {
        return -1;
    }

    key_t key = ftok(key_path, key_id);
    if(key == -1) {
        return -1;
    }

    return msgget(key, IPC_CREAT | IPC_EXCL | 0666);
}

int mqueue_get(const char *key_path, char key_id) {
    if(!key_path) {
        return -1;
    }

    key_t key = ftok(key_path, key_id);
    if(key == -1) {
        return -1;
    }

    return msgget(key, 0666);
}

int mqueue_send(int id, struct mqueue_buf *msg) {
    if(id == -1 || !msg) {
        return 0;
    }

    return (msgsnd(id, msg, sizeof(msg->mtext), 0) != -1);
}

int mqueue_receive(int id, struct mqueue_buf *msg, long type) {
    if(id == -1 || !msg || type <= 0) {
        return 0;
    }

    return (msgrcv(id, msg, sizeof(msg->mtext), type, 0) != -1);
}

int mqueue_destroy(int id) {
    if(id == -1) {
        return 0;
    }

    return (msgctl(id, IPC_RMID, NULL) != -1);
}

int sem_create(int n, const char *key_path, char key_id) {
    if(n <= 0 || !key_path) {
        return -1;
    }

    key_t key = ftok(key_path, key_id);
    if(key == -1) {
        return -1;
    }

    return semget(key, n, IPC_CREAT | IPC_EXCL | 0666);
}

int sem_get(const char *key_path, char key_id) {
    if(!key_path) {
        return -1;
    }

    key_t key = ftok(key_path, key_id);
    if(key == -1) {
        return -1;
    }

    return semget(key, 1, 0666);
}

semerr_t sem_set_value(int id, int i, int val) {
    if(id == -1 || i < 0 || val < 0) {
        return SEM_GENERIC_ERR;
    }

    union semun arg = {.val = val};

    if(semctl(id, i, SETVAL, arg) == -1) {
        if(errno == ERANGE) {
            return SEM_RANGE_ERR;
        }

        return SEM_GENERIC_ERR;
    }

    return SEM_SUCCESS;
}

semerr_t sem_set_all(int id, int num, int val) {
    if(id == -1 || num <= 0 || val < 0) {
        return SEM_GENERIC_ERR;
    }

    unsigned short *values = (unsigned short *)malloc(sizeof(unsigned short) * num);
    if(!values) {
        return SEM_MALLOC_ERR;
    }

    for(int k = 0; k < num; k++) {
        values[k] = val;
    }

    union semun arg = {.array = values};

    if(semctl(id, 0, SETALL, arg) == -1) {
        free(values);

        if(errno == ERANGE) {
            return SEM_RANGE_ERR;
        }

        return SEM_GENERIC_ERR;
    }

    free(values);

    return SEM_SUCCESS;
}

semerr_t sem_wait_zero(int id, int i, int timeout_s){
    if(id == -1 || i < 0 || timeout_s <= 0) {
        return SEM_GENERIC_ERR;
    }

    struct sembuf sops_attesa = {
        .sem_num = i,
        .sem_op = 0,
        .sem_flg = 0
    };

    signal(SIGALRM, void_handler);
    alarm(timeout_s);

    if(semop(id, &sops_attesa, 1) == -1) {
        alarm(0);

        if(errno == EINTR) {
            return SEM_TIMEOUT_ERR;
        }

        return SEM_GENERIC_ERR;
    }

    alarm(0);

    return SEM_SUCCESS;
}

int sem_lock(int id, int i) {
    if(id == -1 || i < 0) {
        return 0;
    }

    struct sembuf sops_decremento = {
        .sem_op = -1,
        .sem_num = i,
        .sem_flg = IPC_NOWAIT
    };

    return (semop(id, &sops_decremento, 1) != -1);
}

int sem_release(int id, int i){
    if(id == -1 || i < 0) {
        return 0;
    }

    struct sembuf sops_incremento = {
        .sem_op = 1,
        .sem_num = i,
        .sem_flg = 0
    };

    return (semop(id, &sops_incremento, 1) != -1);
}

int sem_destroy(int id){
    if(id == -1) {
        return 0;
    }

    return (semctl(id, 0, IPC_RMID) != -1);
}

shmerr_t shmem_create(size_t n, size_t size, const char *key_path, char key_id, shmem_seg *shm) {
    if(n == 0 || size == 0 || !key_path || !shm) {
        return SHM_GENERIC_ERR;
    }

    key_t shmem_key = ftok(key_path, key_id);
    if(shmem_key == -1) {
        return SHM_KEYGEN_ERR;
    }

    shm->id = shmget(shmem_key, n * size, IPC_CREAT | IPC_EXCL | 0666);
    if(shm->id == -1) {
        return SHM_CREATE_ERR;
    }

    key_t sem_key = ftok(key_path, key_id + 100);
    if(sem_key == -1) {
        return SHM_KEYGEN_ERR;
    }

    shm->id_sem = semget(sem_key, 1, IPC_CREAT | IPC_EXCL | 0666);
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

    return SHM_SUCCESS;
}

shmerr_t shmem_get(const char *key_path, char key_id, shmem_seg *shm) {
    if(!key_path || !shm) {
        return SHM_GENERIC_ERR;
    }

    key_t shmem_key = ftok(key_path, key_id);
    if(shmem_key == -1) {
        return SHM_KEYGEN_ERR;
    }

    shm->id = shmget(shmem_key, 1, 0666);
    if(shm->id == -1) {
        return SHM_CREATE_ERR;
    }

    key_t sem_key = ftok(key_path, key_id + 100);
    if(sem_key == -1) {
        return SHM_KEYGEN_ERR;
    }

    shm->id_sem = semget(sem_key, 1, 0666);
    if(shm->id_sem == -1) {
        return SHM_SEM_CREATE_ERR;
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

shmerr_t shmem_write(void *data, size_t n, size_t size, shmem_seg *shm) {
    if(!data || n == 0 || size == 0 || !shm) {
        return SHM_GENERIC_ERR;
    }

    if(n * size > shm->size) {
        return SHM_SIZE_ERR;
    }

    if(!sem_lock(shm->id_sem, 0)) {
        return SHM_LOCK_ERR;
    }

    if(!memcpy(shm->segment, data, n * size)) {
        return SHM_WRITE_ERR;
    }

    if(!sem_release(shm->id_sem, 0)) {
        return SHM_RELEASE_ERR;
    }

    return SHM_SUCCESS;
}

shmerr_t shmem_read(void *data, size_t n, size_t size, shmem_seg *shm) {
    if(!data || n == 0 || size == 0 || !shm) {
        return SHM_GENERIC_ERR;
    }

    if(n * size > shm->size) {
        return SHM_SIZE_ERR;
    }

    if(!sem_lock(shm->id_sem, 0)) {
        return SHM_LOCK_ERR;
    }

    if(!memcpy(data, shm->segment, n * size)) {
        return SHM_READ_ERR;
    }

    if(!sem_release(shm->id_sem, 0)) {
        return SHM_RELEASE_ERR;
    }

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

    if(!sem_destroy(shm->id_sem)) {
        shm_err = SHM_SEM_DESTROY_ERR;
    }

    if(shmctl(shm->id, IPC_RMID, NULL) == -1) {
        shm_err = SHM_DESTROY_ERR;
    }

    return shm_err;
}
