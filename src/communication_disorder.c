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
// parametri ausiliari

int main(int argc, char *argv[]){
    if(argc != 3) {
        LOG_ERROR("COMMUNICATION DISORDER", "Numero di argomenti errato");
    }

    char *ftok_file_path = argv[1];
    int stop_duration = 0;

    if (!string_to_int(argv[2], &stop_duration) || stop_duration <= 0) {
        LOG_ERROR("COMMUNICATION DISORDER", "Argomento stop_duration non valido");
    }
    
    // Semaforo cassa
    int id_sem_seats_cassa = sem_get(ftok_file_path, ID_SEM_SEATS_OPERATORI_CASSA);
    if (id_sem_seats_cassa == -1) {
        LOG_ERROR("COMMUNICATION DISORDER", "Impossibile recuperare semaforo operatori CASSA!");
        exit(EXIT_FAILURE);
    }

    // Numero postazioni cassa dalla memoria condivisa
    shmem_seg shmem_stazioni = {-1, (void *)-1, 0, -1};
    Stazione stazioni[NUM_STAZIONI_DISTRIBUZIONE];

    if (shmem_get_ro(ftok_file_path, ID_SHMEM_STAZIONI, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("COMMUNICATION DISORDER", "Impossibile recuperare memoria condivisa stazioni!");
        exit(EXIT_FAILURE);
    }

    if (shmem_read(stazioni, NUM_STAZIONI_DISTRIBUZIONE, sizeof(Stazione), &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("COMMUNICATION DISORDER", "Impossibile leggere memoria condivisa stazioni!");
        exit(EXIT_FAILURE);
    }

    int num_postazione_cassa = stazioni[TS_CASSA].posti_lavoro_totali;

    // ----- Blocco postazioni cassa ------
    // LOG_ERROR solo perchè è rosso e si nota di più
    LOG_ERROR("COMMUNICATION DISORDER", "Blocco postazioni cassa per %d secondi", stop_duration);

    for(int i = 0; i < num_postazione_cassa; i++) {
        if(sem_lock(id_sem_seats_cassa, i) != SEM_SUCCESS){
            LOG_ERROR("COMMUNICATION DISORDER", "Impossibile bloccare postazione cassa %d", i);
            exit(EXIT_FAILURE);
        }
    }
    
    // Attesa con sleep
    LOG_ERROR("COMMUNICATION DISORDER", "Cassa bloccata, attesa %d secondi", stop_duration);
    sleep_ns(stop_duration * n_nano_secs);

    // ----- Sblocco postazioni cassa ------
    LOG_ERROR("COMMUNICATION DISORDER", "Sblocco postazioni cassa");
    for(int i = 0; i < num_postazione_cassa; i++) {
        if(sem_release(id_sem_seats_cassa, i) != SEM_SUCCESS) {
            LOG_ERROR("COMMUNICATION DISORDER", "Impossibile sbloccare postazione cassa %d", i);
            exit(EXIT_FAILURE);
        }
    }
    
    LOG_ERROR("COMMUNICATION DISORDER", "Postazioni cassa sbloccate");
    
    return EXIT_SUCCESS;
}
*/