#include <utility.h>
#include <stazione_distribuzione.h>

#include <ipc/message_queue.h>
#include <ipc/semaphores.h>
#include <ipc/shared_memory.h>

shmem_seg mem = {-1, (void *)-1, 0, -1};
Stazione s[4];

Stazione old[4];

int main(void) {
    while(shmem_get_ro("./input/token.key", ID_SHMEM_STAZIONI, &mem) != SHM_SUCCESS);

    for(;;) {
        if(shmem_read(s, 4, sizeof(Stazione), &mem) != SHM_SUCCESS) {
            break;
        }

        if(memcmp(old, s, sizeof(Stazione) * 4) == 0) {
            continue;
        }

        memcpy(old, s, sizeof(Stazione) * 4);

        printf("\nPRIMI:\n");
        for(int k = 0; k < s[0].num_piatti; k++) {
            printf("%3d ", s[0].quant[k]);
        }
        printf("\nSECONDI:\n");
        for(int k = 0; k < s[1].num_piatti; k++) {
            printf("%3d ", s[1].quant[k]);
        }
        printf("\nDESSERT:\n");
        for(int k = 0; k < s[2].num_dolci; k++) {
            printf("%3d ", s[2].quant_dolci[k]);
        }
        for(int k = 0; k < s[2].num_caffe; k++) {
            printf("%3d ", s[2].quant_caffe[k]);
        }

        printf("\nCASSA: $ %.2f\n", s[3].ricavo_totale);
    }

    return 0;
}

/*





//In un secondo terminale, da linea di comando si manda un comando del tipo: ""./communication_disorder input/token.key STOP_DURATION"

#define _GNU_SOURCE
#include <utility.h>
#include <stazione_distribuzione.h>
#include <ipc/semaphores.h>
#include <ipc/shared_memory.h>

int main(int argc, char *argv[]) {
    // Controllo argomenti con LOG_ERROR
    if (argc != 4) {
        LOG_ERROR("DISORDER", "Numero di argomenti errato! SINOSSI: %s <STOP_DURATION> <file_chiave> <n_nano_secs>", argv[0]);
        exit(EXIT_FAILURE);
    }

    int stop_duration = atoi(argv[1]);
    char *ftok_path = argv[2];
    long n_nano_secs = atol(argv[3]);

    // Recupero del semaforo cassa
    int id_sem_cassa = sem_get(ftok_path, GET_SEM_SEATS_OPERATORI_FTOK_ID(TS_CASSA));
    if (id_sem_cassa == -1) {
        LOG_ERROR("DISORDER", "Impossibile ottenere il semaforo postazioni della stazione CASSA!");
        exit(EXIT_FAILURE);
    }

    // Lettura parametri ausiliari dalla memoria condivisa per n_nano_secs
    shmem_seg shmem_aux = {-1, (void *)-1, 0, -1};
    AuxParams aux;
    if (shmem_get_ro(ftok_path, ID_SHMEM_AUX_PAR, &shmem_aux) != SHM_SUCCESS) {
        LOG_ERROR("DISORDER", "Errore: simulazione non attiva o memoria condivisa non accessibile.");
        exit(EXIT_FAILURE);
    }
    shmem_read(&aux, 1, sizeof(AuxParams), &shmem_aux);

    // Lettura configurazione stazioni dalla memoria condivisa
    shmem_seg shm_stazioni;
    Stazione stazioni[NUM_STAZIONI_DISTRIBUZIONE];
    if (shmem_get_ro(ftok_path, ID_SHMEM_STAZIONI, &shm_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("DISORDER", "Impossibile ottenere la memoria condivisa delle stazioni!");
        exit(EXIT_FAILURE);
    }
    shmem_read(stazioni, NUM_STAZIONI_DISTRIBUZIONE, sizeof(Stazione), &shm_stazioni);
    
    int num_posti = stazioni[TS_CASSA].posti_lavoro_totali;

    // ----- BLOCCO CASSA -----
    LOG_ERROR("DISORDER", "ATTENZIONE: Guasto tecnico! Interruzione pagamenti per %d secondi...", stop_duration);

    // Blocco della cassa: acquisizione forzata di tutte le postazioni
    for (int i = 0; i < num_posti; i++) {
        if (sem_lock(id_sem_cassa, i) != SEM_SUCCESS) {
            LOG_ERROR("DISORDER", "Errore critico durante il blocco della postazione %d!", i);
        }
    }

    // Attesa della durata STOP_DURATION (in secondi reali)
    sleep_ns((time_t)stop_duration_minutes * aux.n_nano_secs);

    // ----- RILASCIO CASSA -----
    for (int i = 0; i < num_posti; i++) {
        if (sem_release(id_sem_cassa, i) != SEM_SUCCESS) {
            LOG_ERROR("DISORDER", "Errore critico durante il rilascio della postazione %d!", i);
        }
    }

    LOG_ERROR("DISORDER", "Guasto risolto: le comunicazioni con la cassa sono state ripristinate.");
    
    return 0;
}
*/