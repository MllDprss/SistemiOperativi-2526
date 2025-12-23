#include <utility.h>
#include <stazione_distribuzione.h>

#include <ipc/message_queue.h>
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

    sigaction(SIG_EVENTO_MENSA, &sa, NULL);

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

    if(sem_lock(id_sem_ctrl_operatori, 0) != SEM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile decrementare il semaforo controllo OPERATORI!");
        exit(EXIT_FAILURE);
    }

    LOG_OPR("Sono stato correttamente assegnato alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));

    if(shmem_get(ftok_file_path, ID_SHMEM_SSTATUS, &shmem_sstatus) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile ottenere il segmento di memoria dello stato della simulazione!");
        exit(EXIT_FAILURE);
    }
    if(shmem_get(ftok_file_path, ID_SHMEM_STAZIONI, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile ottenere il segmento di memoria delle stazioni!");
        exit(EXIT_FAILURE);
    }
    if(shmem_read(stazioni, 4, sizeof(Stazione), &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile leggere dal segmento di memoria delle stazioni!");
        exit(EXIT_FAILURE);
    }

    raise(SIGSTOP);

    int assegnato = -1;

    int id_sem_wk_seats = stazioni[stazione_assegnata].id_sem_seats_operatori;
    char ftok_sem_id = -1;
    char ftok_mqueue_id = -1;
    int nof_seats = stazioni[stazione_assegnata].posti_lavoro_totali;

    switch(stazione_assegnata) {
        case PRIMI:
            ftok_sem_id = ID_SEM_SEATS_OPERATORI_PRIMI;
            ftok_mqueue_id = ID_MQUEUE_UTENTI_PRIMI;
            break;

        case SECONDI:
            ftok_sem_id = ID_SEM_SEATS_OPERATORI_SECONDI;
            break;

        case DESSERT:
            ftok_sem_id = ID_SEM_SEATS_OPERATORI_DESSERT;
            break;

        case CASSA:
            ftok_sem_id = ID_SEM_SEATS_OPERATORI_CASSA;
            break;

        case NESSUNA:
            break;
    }

    id_sem_wk_seats = sem_get(ftok_file_path, ftok_sem_id);
    if(id_sem_wk_seats == -1) {
        LOG_ERROR("OPERATORE", "Impossibile recuperare id semaforo controllo postazioni (stazione %s)!", STAZIONE_TO_STR(stazione_assegnata));
        exit(EXIT_FAILURE);
    }

    int id_coda_utenti = mqueue_get(ftok_file_path, ftok_mqueue_id);

    for(;;) {
        pause();

        if(sim_status == SSTATUS_END_SIM) {
            break;
        }

        if(shmem_read(stazioni, 4, sizeof(Stazione), &shmem_stazioni) != SHM_SUCCESS) {
            LOG_ERROR("OPERATORE", "Impossibile leggere dal segmento di memoria delle stazioni!");
            exit(EXIT_FAILURE);
        }

        switch(sim_status) {
            case SSTATUS_START_DAY:
                LOG_OPR("Cerco un posto disponibile nella stazione %s!", STAZIONE_TO_STR(stazione_assegnata));

                for(int k = 0; k < nof_seats; k++) {
                    if(sem_lock_nowait(id_sem_wk_seats, k) == SEM_SUCCESS) {
                        assegnato = k;
                        break;
                    } else {
                        LOG_OPR("Postazione occupata, passo alla prossima!");
                    }
                }

                if(assegnato >= 0) {
                    LOG_OPR("Ho preso posizione alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
                } else {
                    LOG_OPR("Tutte le postazioni sono occupate, mi metto in attesa!");
                }
                break;

            case SSTATUS_END_DAY:
                if(assegnato >= 0) {
                    LOG_OPR("Ho lasciato la postazione alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
                    if(sem_release(id_sem_wk_seats, assegnato) != SEM_SUCCESS) {
                        LOG_ERROR("OPERATORE", "Impossibile incrementare il semaforo controllo postazioni (stazione %s)!", STAZIONE_TO_STR(stazione_assegnata));
                        exit(EXIT_FAILURE);
                    }
                } else {
                    LOG_OPR("Me ne torno a casa!");
                }

                assegnato = -1;
                break;

            case SSTATUS_OPEN:
                if(assegnato < 0) {
                    break;
                }

                if(id_coda_utenti == -1) {
                    break;
                }

                while(sim_status == SSTATUS_OPEN) {
                    LOG_OPR("Attendo che arrivi un UTENTE alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
                    pid_t pid_servito = -1;
                    if(!mqueue_receive(id_coda_utenti, MQUEUE_TYPE_STD_USER_ARRIVED, &pid_servito)) {
                        LOG_OPR("Non ci sono piu' utenti in coda!");
                        continue;
                    }

                    LOG_OPR("Si è presentato l'utente %d!", pid_servito);
                    kill(pid_servito, SIGCONT);

                    sem_lock(stazioni[PRIMI].id_sem_srvc_utenti, assegnato);
                    LOG_OPR("L'utente %d e' andato via!", pid_servito);
                }
        }
    }

    if(sem_lock(id_sem_ctrl_operatori, 0) != SEM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile decrementare il semaforo controllo OPERATORI!");
        exit(EXIT_FAILURE);
    }

    LOG_OPR("Sono stato terminato correttamente!");

    return EXIT_SUCCESS;
}
