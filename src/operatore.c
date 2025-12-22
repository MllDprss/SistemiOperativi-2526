#include <utility.h>
#include <stazione_distribuzione.h>

#include <ipc/semaphores.h>
#include <ipc/shared_memory.h>

TipoStazione stazione_assegnata = NESSUNA;
char *ftok_file_path = NULL;

Stazione stazioni[NUM_STAZIONI_DISTRIBUZIONE];
shmem_seg shmem_stazioni = {-1, (void *)-1, 0, -1};
shmem_seg shmem_sstatus = {-1, (void *)-1, 0, -1};

volatile int sim_status = -1;

void handle_signal(int sig) {
    (void)sig;

    shmem_read((void *)&sim_status, 1, sizeof(int), &shmem_sstatus);
}

int main(int argc, char *argv[]) {
    struct sigaction sa;

    sa.sa_handler = handle_signal;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    sigaction(SIGUSR1, &sa, NULL);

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

    LOG_OPR("Operatore correttamente assegnato a stazione %s!", STAZIONE_TO_STR(stazione_assegnata));

    shmem_get(ftok_file_path, ID_SHMEM_SSTATUS, &shmem_sstatus);
    shmem_get(ftok_file_path, ID_SHMEM_STAZIONI, &shmem_stazioni);

    raise(SIGSTOP);

    int assegnato = 0;

    for(;;) {
        pause();

        if(sim_status == SSTATUS_END_SIM) {
            break;
        }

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

        if(sim_status == SSTATUS_END_DAY) {
            if(assegnato > 0) {
                LOG_OPR("Ho lasciato la postazione alla stazione %s", STAZIONE_TO_STR(stazione_assegnata));
                sem_release(id_sem_wk_seats, assegnato - 1);
            } else {
                LOG_OPR("Me ne torno a casa!");
            }

            assegnato = 0;
        } else if(sim_status == SSTATUS_START_DAY) {
            id_sem_wk_seats = sem_get(ftok_file_path, ftok_id);
            if(id_sem_wk_seats == -1) {
            LOG_ERROR("OPERATORE", "Impossibile recuperare id semaforo controllo postazioni (stazione %s)!", STAZIONE_TO_STR(stazione_assegnata));
                exit(EXIT_FAILURE);
            }

            LOG_OPR("Cerco un posto disponibile nella stazione %s!", STAZIONE_TO_STR(stazione_assegnata));

            for(int k = 0; k < nof_seats; k++) {
                if(sem_lock_nowait(id_sem_wk_seats, k) == SEM_SUCCESS) {
                    assegnato = k + 1;
                    break;
                } else {
                    LOG_OPR("Postazione occupata, passo alla prossima!");
                }
            }

            if(assegnato > 0) {
                LOG_OPR("Ho preso posizione alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
            } else {
                LOG_OPR("Tutte le postazioni sono occupate, mi metto in attesa!");
            }
        }
    }

    sem_lock(id_sem_ctrl_operatori, 0);

    LOG_OPR("Addio!");

    return EXIT_SUCCESS;
}
