#include <utility.h>
#include <stazione_distribuzione.h>

#include <ipc/semaphores.h>
#include <ipc/shared_memory.h>

TipoStazione stazione_assegnata = NESSUNA;
char *ftok_file_path = NULL;

Stazione stazioni[NUM_STAZIONI_DISTRIBUZIONE];
shmem_seg shmem_stazioni = {-1, (void *)-1, 0, -1};

void handle_signal(int sig) {
    if(sig != SIGSTARTSIM) {
        return;
    }

    shmem_get(ftok_file_path, ID_SHMEM_STAZIONI, &shmem_stazioni);
    shmem_read(stazioni, 4, sizeof(Stazione), &shmem_stazioni);

    int id_sem_wk_seats = stazioni[stazione_assegnata].id_sem_wk_seats;
    char ftok_id = -1;
    int nof_seats = stazioni[stazione_assegnata].posti_lavoro_totali;

    switch(stazione_assegnata) {
        case PRIMI:
            ftok_id = ID_SEM_WK_SEATS_PRIMI;
            break;

        case SECONDI:
            ftok_id = ID_SEM_WK_SEATS_SECONDI;
            break;

        case DESSERT:
            ftok_id = ID_SEM_WK_SEATS_DESSERT;
            break;

        case CASSA:
            ftok_id = ID_SEM_WK_SEATS_CASSA;
            break;

        case NESSUNA:
            break;
    }

    id_sem_wk_seats = sem_get(ftok_file_path, ftok_id);
    if(id_sem_wk_seats == -1) {
        LOG_ERROR("OPERATORE", "Impossibile recuperare id semaforo controllo postazioni (stazione %s)!", STAZIONE_TO_STR(stazione_assegnata));
        exit(EXIT_FAILURE);
    }

    LOG("OPERATORE", "Cerco un posto disponibile nella stazione %s!", STAZIONE_TO_STR(stazione_assegnata));

    int found = 0;
    for(int k = 0; k < nof_seats; k++) {
        if(sem_lock_nowait(id_sem_wk_seats, k) == SEM_SUCCESS) {
            found = 1;
            break;
        } else {
            LOG("OPERATORE", "Postazione occupata, passo alla prossima!");
        }
    }

    if(found) {
        LOG("OPERATORE", "Ho preso posizione alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
    } else {
        LOG("OPERATORE", "Tutte le postazioni sono occupate, mi metto in attesa!");
    }

    exit(EXIT_SUCCESS);
}

int main(int argc, char *argv[]) {
    signal(SIGSTARTSIM, handle_signal);

    if(argc != ARG_COUNT_OPERATORE) {
        LOG_ERROR("OPERATORE", "Numero di argomenti errato! SINOSSI: %s <file_chiave> <stazione>", argv[0]);
        exit(EXIT_FAILURE);
    }

    ftok_file_path = argv[1];
    if(!string_to_int(argv[2], &stazione_assegnata)) {
        LOG_ERROR("OPERATORE", "Codice della stazione assegnata non valido!");
        exit(EXIT_FAILURE);
    }

    int id_sem_ctrl_operatori = sem_get(ftok_file_path, ID_SEM_CTRL_OPERATORI);
    if(id_sem_ctrl_operatori == -1) {
        LOG_ERROR("OPERATORE", "Id del semaforo di controllo non valido!");
        exit(EXIT_FAILURE);
    }

    sem_lock(id_sem_ctrl_operatori, 0);

    LOG("OPERATORE", "Operatore correttamente assegnato a stazione %s!", STAZIONE_TO_STR(stazione_assegnata));

    raise(SIGSTOP);
    pause();

    return EXIT_SUCCESS;
}
