#include <utility.h>
#include <stazione_distribuzione.h>
#include <priority_queue.h>

#include <ipc/message_queue.h>
#include <ipc/semaphores.h>
#include <ipc/shared_memory.h>

// --- GLOBALI ---
volatile int stato_simulazione = -1;

char *ftok_file_path = NULL;

Stazione stazioni[NUM_STAZIONI_DISTRIBUZIONE];
PQueue *preference_primi = NULL;
PQueue *preference_secondi = NULL;

// --- RISORSE IPC ---
shmem_seg shmem_stazioni = {-1, (void *)-1, 0, -1};
shmem_seg shmem_sstatus = {-1, (void *)-1, 0, -1};

int id_code_stazioni[NUM_STAZIONI_DISTRIBUZIONE];

int id_sem_ctrl_utenti = -1;

// --- FUNZIONI ---
void termina_processo(void);

void signal_handler(int sig) {
    (void)sig; // Rimuove i warning di "variabile inutilizzata".

    if(sig == SIGINT) termina_processo();

    shmem_read((void *)&stato_simulazione, 1, sizeof(int), &shmem_sstatus);
}

void termina_processo(void) {
    kill(getppid(), SIG_FIGLIO_INT);
    exit(EXIT_FAILURE);
}

void free_resources(void) {
    if(preference_primi) {
        pqueue_free(&preference_primi);
    }

    if(preference_secondi) {
        pqueue_free(&preference_secondi);
    }
}

int load_ipc_resources(void) {
    if(shmem_get_ro(ftok_file_path, ID_SHMEM_SSTATUS, &shmem_sstatus) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile ottenere la memoria condivisa dello stato della simulazione!");
        return 0;
    }

    if(shmem_get_ro(ftok_file_path, ID_SHMEM_STAZIONI, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile ottenere la memoria condivisa delle stazioni!");
        return 0;
    }

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        id_code_stazioni[s] = mqueue_get(ftok_file_path, GET_MQUEUE_UTENTI_FTOK_ID(s));
        if(id_code_stazioni[s] == -1) {
            LOG_ERROR("UTENTE", "Impossibile ottenere la coda utenti della stazione %s!", STAZIONE_TO_STR(s));
            return 0;
        }
    }

    return 1;
}

void scegli_piatti(MenuScelto *menu_scelto, FiltroPiatto filtro) {
    char *nome_piatto = NULL;

    clock_t tstart = clock();
    if(!preference_primi) {
        preference_primi = pqueue_create(stazioni[TS_PRIMI].num_piatti);

        for(int k = 0; k < stazioni[TS_PRIMI].num_piatti; k++) {
            pqueue_append(preference_primi, k, rand() % 100 + 1);
        }
    }
    if(!preference_secondi) {
        preference_secondi = pqueue_create(stazioni[TS_SECONDI].num_piatti);

        for(int k = 0; k < stazioni[TS_SECONDI].num_piatti; k++) {
            pqueue_append(preference_secondi, k, rand() % 100 + 1);
        }
    }
    clock_t tend = clock();

    LOG_ERROR("DEBUG PQUEUE", "Ci ha messo %.15lf!", (double)(tend - tstart) / CLOCKS_PER_SEC);

    // Primi
    if(filtro == FP_TUTTI || filtro == FP_PRIMO) {
        // Sono finiti tutti i primi piatti
        if(pqueue_length(preference_secondi) == 0) {
            menu_scelto->primo = -1;
            return;
        }

        pqueue_top(preference_primi, &menu_scelto->primo);
        nome_piatto = stazioni[TS_PRIMI].piatti[menu_scelto->primo];

        LOG_USR("Scelgo un PRIMO piatto di %s!", nome_piatto);
    }

    // Secondi
    if(filtro == FP_TUTTI || filtro == FP_SECONDO) {
        // Sono finiti tutti i secondi piatti
        if(pqueue_length(preference_secondi) == 0) {
            menu_scelto->secondo = -1;
            return;
        }

        pqueue_top(preference_secondi, &menu_scelto->secondo);
        nome_piatto = stazioni[TS_SECONDI].piatti[menu_scelto->secondo];

        LOG_USR("Scelgo un SECONDO piatto di %s!", nome_piatto);
    }

    // Dessert
    if(filtro == FP_TUTTI || filtro == FP_DOLCE || filtro == FP_CAFFE) {
        if(rand() % 2 == 0) {
            menu_scelto->dolce = rand() % stazioni[TS_DESSERT].num_dolci;
            menu_scelto->caffe = -1;
            nome_piatto = stazioni[TS_DESSERT].dolci[menu_scelto->dolce];
        } else {
            menu_scelto->caffe = rand() % stazioni[TS_DESSERT].num_caffe;
            menu_scelto->dolce = -1;
            nome_piatto = stazioni[TS_DESSERT].caffe[menu_scelto->caffe];
        }

        LOG_USR("Scelgo un DESERT di %s!", nome_piatto);
    }
}

int main(int argc, char *argv[]) {
    atexit(free_resources);

    handle_signal(SIG_EVENTO_MENSA, signal_handler);
    handle_signal(SIGINT, signal_handler);

    srand(time(NULL) ^ getpid());

    if(argc != ARG_COUNT_UTENTE) {
        LOG_ERROR("UTENTE", "Numero di argomenti errato! SINOSSI -> %s <file_chiave>", argv[0]);
        exit(EXIT_FAILURE);
    }

    ftok_file_path = argv[1];

    id_sem_ctrl_utenti = sem_get(ftok_file_path, ID_SEM_CTRL_UTENTI);
    if(id_sem_ctrl_utenti == -1) {
        LOG_ERROR("UTENTE", "Id del semaforo di controllo non valido!");
        exit(EXIT_FAILURE);
    }

    sem_lock(id_sem_ctrl_utenti, 0);
    LOG_USR("Utente inizializzato!");

    raise(SIGSTOP);

    if(!load_ipc_resources()) {
        termina_processo();
    }

    shmem_read(stazioni, NUM_STAZIONI_DISTRIBUZIONE, sizeof(Stazione), &shmem_stazioni);

    for(;;) {
        pause();

        if(stato_simulazione == SSTATUS_END_SIM) {
            break;
        }

        if(stato_simulazione == SSTATUS_END_DAY) {
            LOG_USR("Torno a casa!");
            continue;
        }

        if(stato_simulazione == SSTATUS_OPEN) {
            LOG_USR("Entro nella mensa!");

            UserRequest request = {.user_pid = getpid()};
            scegli_piatti(&request.menu, FP_TUTTI);

            TipoStazione s = TS_PRIMI;
            while(s <= TS_CASSA) {
                switch(s) {
                    case TS_PRIMI:
                        request.filter = FP_PRIMO;
                        break;
                    case TS_SECONDI:
                        request.filter = FP_SECONDO;
                        break;
                    case TS_DESSERT:
                        if(request.menu.dolce != -1) {
                            request.filter = FP_DOLCE;
                        } else {
                            request.filter = FP_CAFFE;
                        }
                        break;
                    case TS_CASSA:
                        request.filter = FP_TUTTI;
                        break;
                    default:
                        break;
                }

                mqueue_send(id_code_stazioni[s], MQUEUE_TYPE_STD_USER_ARRIVED, &request, sizeof(UserRequest));
                LOG_USR("Mi metto in coda alla stazione %s!", STAZIONE_TO_STR(s));

                OperatorResponse response;
                mqueue_receive(id_code_stazioni[s], getpid(), &response, sizeof(OperatorResponse));

                if(s != TS_CASSA && !response.available) {
                    LOG_USR("Il Piatto che ho scelto non e' disponibile!");

                    if(s == TS_PRIMI) {
                        pqueue_pop(preference_primi);
                        scegli_piatti(&request.menu, FP_PRIMO);

                        if(request.menu.primo == -1) {
                            s++;

                            LOG_USR("Non ci sono piu' piatti alla stazione %s!", STAZIONE_TO_STR(s - 1));
                        }
                    } else if(s == TS_SECONDI) {
                        pqueue_pop(preference_secondi);
                        scegli_piatti(&request.menu, FP_SECONDO);

                        if(request.menu.secondo == -1) {
                            if(request.menu.primo == -1) {
                                s = TS_NESSUNA;
                            } else {
                                s++;
                            }

                            LOG_USR("Non ci sono piu' piatti alla stazione %s!", STAZIONE_TO_STR(s - 1));
                        }
                    }
                    continue;
                } else {
                    int tsleep = genera_valore_intervallo(stazioni[s].tempo_medio_servizio, 50);

                    sleep_ns(tsleep);
                    sem_release(stazioni[s].id_sem_srvc_utenti, response.id_sem);

                    if(s == TS_CASSA) {
                        LOG_USR("Ho pagato $ %.2f!", response.price);
                    } else {
                        LOG_USR("Ho preso il piatto!");
                    }
                }

                s++;
                if(s == TS_CASSA) termina_processo();
            }
        }
    }

    sem_lock(id_sem_ctrl_utenti, 0);

    LOG_USR("Sono stato terminato correttamente!");

    return EXIT_SUCCESS;
}
