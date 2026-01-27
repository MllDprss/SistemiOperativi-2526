#include <utility.h>
#include <stazione_distribuzione.h>

#include <ipc/message_queue.h>
#include <ipc/semaphores.h>
#include <ipc/shared_memory.h>

TipoStazione stazione_assegnata = TS_NESSUNA;
char *ftok_file_path = NULL;

Stazione stazioni[NUM_STAZIONI_DISTRIBUZIONE];
shmem_seg shmem_stazioni = {-1, (void *)-1, 0, -1};
shmem_seg shmem_sstatus = {-1, (void *)-1, 0, -1};

volatile int sim_status = -1;

void signal_handler(int sig) {
    (void)sig;

    shmem_read((void *)&sim_status, 1, sizeof(int), &shmem_sstatus);
}

void termina_processo(void) {
    kill(getppid(), SIG_FIGLIO_INT);
    exit(EXIT_FAILURE);
}

int main(int argc, char *argv[]) {
    handle_signal(SIG_EVENTO_MENSA, signal_handler);

    srand(time(NULL) ^ getpid());

    if(argc != ARG_COUNT_OPERATORE) {
        LOG_ERROR("OPERATORE", "Numero di argomenti errato! SINOSSI: %s <file_chiave> <stazione>", argv[0]);
        exit(EXIT_FAILURE);
    }

    ftok_file_path = argv[1];
    if(!string_to_int(argv[2], (int *)&stazione_assegnata)) {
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
    if(shmem_read(stazioni, NUM_STAZIONI_DISTRIBUZIONE, sizeof(Stazione), &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile leggere dal segmento di memoria delle stazioni!");
        exit(EXIT_FAILURE);
    }

    raise(SIGSTOP);

    int posto_assegnato = -1;
    int posti_lavoro_totali = stazioni[stazione_assegnata].posti_lavoro_totali;
    int id_sem_seats_operatori = stazioni[stazione_assegnata].id_sem_seats_operatori;
    int id_mqueue_utenti = stazioni[stazione_assegnata].id_mqueue_utenti;

    for(;;) {
        pause();

        if(sim_status == SSTATUS_END_SIM) {
            break;
        }

        if(shmem_read(stazioni, NUM_STAZIONI_DISTRIBUZIONE, sizeof(Stazione), &shmem_stazioni) != SHM_SUCCESS) {
            LOG_ERROR("OPERATORE", "Impossibile leggere dal segmento di memoria delle stazioni!");
            termina_processo();
        }

        switch(sim_status) {
            case SSTATUS_START_DAY:
                LOG_OPR("Cerco un posto disponibile nella stazione %s!", STAZIONE_TO_STR(stazione_assegnata));

                for(int k = 0; k < posti_lavoro_totali && posto_assegnato == -1; k++) {
                    if(sem_lock_nowait(id_sem_seats_operatori, k) == SEM_SUCCESS) {
                        posto_assegnato = k;
                    } else {
                        LOG_OPR("Postazione occupata, passo alla prossima!");
                    }
                }

                if(posto_assegnato >= 0) {
                    LOG_OPR("Ho preso posizione alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
                } else {
                    LOG_OPR("Tutte le postazioni sono occupate, mi metto in attesa!");
                }
                break;

            case SSTATUS_END_DAY:
                if(posto_assegnato >= 0) {
                    LOG_OPR("Ho lasciato la postazione alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
                    if(sem_release(id_sem_seats_operatori, posto_assegnato) != SEM_SUCCESS) {
                        LOG_ERROR("OPERATORE", "Impossibile incrementare il semaforo controllo postazioni (stazione %s)!", STAZIONE_TO_STR(stazione_assegnata));
                        termina_processo();
                    }
                } else {
                    LOG_OPR("Me ne torno a casa!");
                }

                posto_assegnato = -1;
                break;

            case SSTATUS_OPEN:
                if(posto_assegnato < 0) {
                    continue;
                }

                if(id_mqueue_utenti == -1) {
                    continue;
                }

                while(sim_status == SSTATUS_OPEN) {
                    //LOG_OPR("Attendo che arrivi un UTENTE alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
                    UserRequest request;
                    if(!mqueue_receive(id_mqueue_utenti, MQUEUE_TYPE_STD_USER_ARRIVED, &request, sizeof(UserRequest))) {
                        LOG_OPR("Non ci sono piu' utenti in coda!");
                        break;
                    }

                    LOG_OPR("Si e' presentato l'utente %d!", request.user_pid);

                    if(shmem_read(stazioni, NUM_STAZIONI_DISTRIBUZIONE, sizeof(Stazione), &shmem_stazioni) != SHM_SUCCESS) {
                        LOG_ERROR("OPERATORE", "Impossibile leggere la memoria condivisa delle stazioni!");
                        termina_processo();
                    }

                    OperatorResponse response;
                    if(stazione_assegnata == TS_CASSA) {
                        response.price = 0;

                        if(request.menu.primo != -1) {
                            response.price += stazioni[TS_CASSA].prezzo_primi;
                        }
                        if(request.menu.secondo != -1) {
                            response.price += stazioni[TS_CASSA].prezzo_secondi;
                        }
                        if(request.menu.dolce != -1 || request.menu.caffe != -1) {
                            response.price += stazioni[TS_CASSA].prezzo_dessert;
                        }

                        response.id_sem = posto_assegnato;
                    } else {
                        int qt = -1;
                        if(stazione_assegnata == TS_PRIMI) {
                            qt = stazioni[stazione_assegnata].quant[request.menu.primo];
                        } else if(stazione_assegnata == TS_SECONDI) {
                            qt = stazioni[stazione_assegnata].quant[request.menu.secondo];
                        } else if(stazione_assegnata == TS_DESSERT) {
                            if(request.filter == FP_DOLCE) {
                                qt = stazioni[stazione_assegnata].quant_dolci[request.menu.dolce];
                            } else {
                                qt = stazioni[stazione_assegnata].quant_caffe[request.menu.caffe];
                            }
                        }

                        LOG_ERROR("DEBUG", "Stazione %s Quantita' %d!", STAZIONE_TO_STR(stazione_assegnata), qt);

                        if(qt == 0) {
                            response.available = 0;
                            response.id_sem = -1;
                        } else {
                            response.available = 1;
                            response.id_sem = posto_assegnato;
                        }
                    }

                    mqueue_send(id_mqueue_utenti, request.user_pid, &response, sizeof(OperatorResponse));

                    sem_lock(stazioni[stazione_assegnata].id_sem_srvc_utenti, posto_assegnato);
                    LOG_OPR("L'utente %d e' andato via!", request.user_pid);
                }
                break;
        }
    }

    if(sem_lock(id_sem_ctrl_operatori, 0) != SEM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile decrementare il semaforo controllo OPERATORI!");
        termina_processo();
    }

    LOG_OPR("Sono stato terminato correttamente!");

    return EXIT_SUCCESS;
}
