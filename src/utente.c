#include <utility.h>
#include <stazione_distribuzione.h>

#include <ipc/message_queue.h>
#include <ipc/semaphores.h>
#include <ipc/shared_memory.h>

#include <array_list.h>

// --- GLOBALI ---
volatile int stato_simulazione = -1;

char *ftok_file_path = NULL;

Stazione stazioni[NUM_STAZIONI_DISTRIBUZIONE];

ArrayList *available_dishes[2];

const AuxParams aux_pars;

// --- RISORSE IPC ---
shmem_seg shmem_stazioni = {-1, (void *)-1, 0, -1};
shmem_seg shmem_sstatus = {-1, (void *)-1, 0, -1};
shmem_seg shmem_aux_par = {-1, (void *)-1, 0, -1};

int id_mqueue_utenti[NUM_STAZIONI_DISTRIBUZIONE];
int id_mqueue_tavoli = -1;

int id_sem_ctrl_utenti = -1;
int id_sem_srvc_utenti = -1;
int id_sem_tavoli = -1;

// --- FUNZIONI ---
void signal_handler(int sig) {
    (void)sig; // Rimuove i warning di "variabile inutilizzata".

    shmem_read((void *)&stato_simulazione, 1, sizeof(int), &shmem_sstatus);
}

void termina_processo(void) {
    kill(getppid(), SIG_FIGLIO_INT);
    exit(EXIT_FAILURE);
}

int load_ipc_resources(void) {
    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        id_mqueue_utenti[s] = mqueue_get(ftok_file_path, GET_MQUEUE_UTENTI_FTOK_ID(s));
        if(id_mqueue_utenti[s] == -1) {
            LOG_ERROR("UTENTE", "Impossibile ottenere la coda utenti della stazione %s!", STAZIONE_TO_STR(s));
            return 0;
        }
    }

    id_mqueue_tavoli = mqueue_get(ftok_file_path, ID_MQUEUE_TABLE_SEATS);
    if(id_mqueue_tavoli == -1) {
        LOG_ERROR("UTENTE", "Impossibile ottenere la coda dei tavoli!");
        return 0;
    }

    id_sem_tavoli = sem_get(ftok_file_path, ID_SEM_TABLE_SEATS);
    if(id_sem_tavoli == -1) {
        LOG_ERROR("UTENTE", "Impossibile ottenere il semaforo di controllo dei tavoli!");
        return 0;
    }

    if(shmem_get_ro(ftok_file_path, ID_SHMEM_SSTATUS, &shmem_sstatus) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile ottenere la memoria condivisa dello stato della simulazione!");
        return 0;
    }

    if(shmem_get_ro(ftok_file_path, ID_SHMEM_STAZIONI, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile ottenere la memoria condivisa delle stazioni!");
        return 0;
    }
    if(shmem_read(stazioni, NUM_STAZIONI_DISTRIBUZIONE, sizeof(Stazione), &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile leggere dalla memoria condivisa delle stazioni!");
        return 0;
    }

    if(shmem_get_ro(ftok_file_path, ID_SHMEM_AUX_PAR, &shmem_aux_par) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile ottenere la memoria condivisa dei parametri ausiliari!");
        return 0;
    }
    if(shmem_read(&aux_pars, 1, sizeof(AuxParams), &shmem_aux_par) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile leggere dalla memoria condivisa dei parametri ausiliari!");
        return 0;
    }

    return 1;
}

void free_all_resources(void) {
    arraylist_free(&available_dishes[TS_PRIMI]);
    arraylist_free(&available_dishes[TS_SECONDI]);
}

void scegli_piatti(MenuScelto *menu_scelto, FiltroPiatto filtro) {
    char *nome_piatto = NULL;

    if(!available_dishes[TS_PRIMI]) {
        available_dishes[TS_PRIMI] = arraylist_create(stazioni[TS_PRIMI].num_piatti);
    }
    if(!available_dishes[TS_SECONDI]) {
        available_dishes[TS_SECONDI] = arraylist_create(stazioni[TS_SECONDI].num_piatti);
    }

    // Primi
    if(filtro == FP_TUTTI || filtro == FP_PRIMO) {
        arraylist_random_choice(available_dishes[TS_PRIMI], &menu_scelto->primo);
        nome_piatto = stazioni[TS_PRIMI].piatti[menu_scelto->primo];

        LOG_USR("Scelgo un PRIMO piatto di %s!", nome_piatto);
    }

    // Secondi
    if(filtro == FP_TUTTI || filtro == FP_SECONDO) {
        arraylist_random_choice(available_dishes[TS_SECONDI], &menu_scelto->secondo);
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

int send_request(UserRequest *request, TipoStazione stazione) {
    FiltroPiatto filter;

    switch(stazione) {
        case TS_PRIMI:
            filter = FP_PRIMO;
            break;
        case TS_SECONDI:
            filter = FP_SECONDO;
            break;
        case TS_DESSERT:
            if(request->menu.dolce != -1) {
                filter = FP_DOLCE;
            } else {
                filter = FP_CAFFE;
            }
            break;
        case TS_CASSA:
            filter = FP_TUTTI;
            break;
        default:
            break;
    }

    request->user_pid = getpid();
    request->filter = filter;

    if(mqueue_send(id_mqueue_utenti[stazione], MQUEUE_TYPE_STD_USER_ARRIVED, request, sizeof(UserRequest)) != MQUEUE_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile inviare la richiesta nella coda di messaggi della stazione %s!", STAZIONE_TO_STR(stazione));
        return 0;
    }

    LOG_USR("Mi metto in coda alla stazione %s!", STAZIONE_TO_STR(stazione));

    return 1;
}

int receive_response(OperatorResponse *response, UserRequest *request, TipoStazione stazione) {
    mqerr_t mqerr = mqueue_receive(id_mqueue_utenti[stazione], getpid(), response, sizeof(OperatorResponse));
    if(mqerr == MQUEUE_GENERIC_ERR) {
        LOG_ERROR("UTENTE", "Impossibile ricevere risposta dalla coda di messaggi della stazione %s!", STAZIONE_TO_STR(stazione));
        return 0;
    }

    char *nome_piatto = NULL;
    if(stazione == TS_PRIMI) {
        nome_piatto = stazioni[stazione].piatti[request->menu.primo];
    } else if(stazione == TS_SECONDI) {
        nome_piatto = stazioni[stazione].piatti[request->menu.secondo];
    } else if(stazione == TS_DESSERT) {
        if(request->filter == FP_DOLCE) {
            nome_piatto = stazioni[stazione].dolci[request->menu.dolce];
        } else {
            nome_piatto = stazioni[stazione].caffe[request->menu.caffe];
        }
    }

    if(stazione != TS_CASSA && !response->available) {
        LOG_USR("Il piatto '%s' non e' disponibile!", nome_piatto);

        if(stazione == TS_PRIMI) {
            arraylist_remove(available_dishes[stazione], request->menu.primo);
            scegli_piatti(&request->menu, FP_PRIMO);
        } else {
            arraylist_remove(available_dishes[stazione], request->menu.secondo);
            scegli_piatti(&request->menu, FP_SECONDO);
        }

        return -1;
    } else {
        int tsleep = genera_valore_intervallo(stazioni[stazione].tempo_medio_servizio, 50);
        sleep_ns(tsleep);
    }

    id_sem_srvc_utenti = sem_get(ftok_file_path, GET_SEM_SRVC_UTENTI_FTOK_ID(stazione));
    if(id_sem_srvc_utenti == -1) {
        LOG_ERROR("UTENTE", "Impossibile ottenere il semaforo del servizio utenti della stazione %s!", STAZIONE_TO_STR(stazione));
        termina_processo();
    }

    if(sem_release(id_sem_srvc_utenti, response->sem_idx) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile rilasciare il semaforo servizio utenti stazione %s!", STAZIONE_TO_STR(stazione));
        return 0;
    }

    if(stazione == TS_CASSA) {
        LOG_USR("Ho pagato $ %.2f!", response->price);
    } else if(response->available) {
        LOG_USR("Ho preso il piatto '%s'!", nome_piatto);
    }

    return 1;
}

int trova_posto_tavola(void) {
    for(int k = 0; k < aux_pars.nof_table_seats; k++) {
        
    }
}

int main(int argc, char *argv[]) {
    atexit(free_all_resources);

    handle_signal(SIG_EVENTO_MENSA, signal_handler);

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

    if(sem_lock(id_sem_ctrl_utenti, 0) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile bloccare il semaforo controllo utenti!");
        exit(EXIT_FAILURE);
    }

    LOG_USR("Utente inizializzato!");
    raise(SIGSTOP);

    if(!load_ipc_resources()) {
        termina_processo();
    }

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

            UserRequest request;
            OperatorResponse response;

            scegli_piatti(&request.menu, FP_TUTTI);

            TipoStazione stazione = TS_PRIMI;
            while(stazione <= TS_CASSA) {
                if(!send_request(&request, stazione)) {
                    termina_processo();
                }

                int recv_resp = receive_response(&response, &request, stazione);
                if(recv_resp == 0) {
                    termina_processo();
                } else if(recv_resp == -1) {
                    stazione--;
                }

                stazione++;
            }
        }
    }

    if(sem_lock(id_sem_ctrl_utenti, 0) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile bloccare il semaforo controllo utenti!");
        exit(EXIT_FAILURE);
    }

    LOG_USR("Sono stato terminato correttamente!");

    return EXIT_SUCCESS;
}
