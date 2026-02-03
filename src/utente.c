#define _GNU_SOURCE

#include <utility.h>
#include <stazione_distribuzione.h>

#include <ipc/message_queue.h>
#include <ipc/semaphores.h>
#include <ipc/shared_memory.h>

#include <array_list.h>

// --- GLOBALI ---
char *ftok_file_path = NULL;

Stazione stazioni[NUM_STAZIONI_DISTRIBUZIONE];

ArrayList *available_dishes[NUM_CATEGORIE_PIATTI] = {NULL, NULL, NULL};

AuxParams par_aux;

Statistiche stat;

// --- RISORSE IPC ---
// Segmenti di memoria condivisa
shmem_seg shmem_statistiche = EMPTY_SHMEM_SEG;
shmem_seg shmem_stazioni    = EMPTY_SHMEM_SEG;
shmem_seg shmem_par_aux     = EMPTY_SHMEM_SEG;
shmem_seg shmem_sim_status  = EMPTY_SHMEM_SEG;

// Id dei semafori
int id_sem_ctrl_utenti                             = -1;
int id_sem_table_seats = -1;
int id_sem_srvc_utenti[NUM_STAZIONI_DISTRIBUZIONE] = {-1, -1, -1, -1};

// Id delle code messaggi
int id_mqueue_table_seats                           = -1;
int id_mqueue_utenti[NUM_STAZIONI_DISTRIBUZIONE]    = {-1, -1, -1, -1};

// --- ENUM CODICI DI RITORNO ---
typedef enum {
    RET_SUCCESS = 0,    // Nessun errore
    RET_INTERR,         // L'utente e' in coda ad una stazione o ai tavoli e la mensa sta chiudendo
    RET_RETRY_CATEGORY, // L'utente ha scelto un altro piatto della stessa categoria
    RET_SKIP_CATEGORY,  // L'utente non ha piu' trovato piatti della categoria
    RET_GIVE_UP,        // L'utente non ha trovato piatti delle categoria PRIMI e SECONDI
    RET_GENERIC_ERR     // Errore generico (non dovuto a stati previsti nella simulazione)
} retcode_t;

// --- FUNZIONI ---
void termina_processo(void) {
    kill(getppid(), SIG_FIGLIO_TERMINATO);
    exit(EXIT_FAILURE);
}

int load_ipc_resources(void) {
    shmem_get(ftok_file_path, KEY_SHMEM_STATISTICHE, &shmem_statistiche);

    shmem_get_ro(ftok_file_path, KEY_SHMEM_STAZIONI, &shmem_stazioni);
    shmem_read(stazioni, &shmem_stazioni);

    shmem_get_ro(ftok_file_path, KEY_SHMEM_PARAMETRI_AUSILIARI, &shmem_par_aux);
    shmem_read(&par_aux, &shmem_par_aux);

    shmem_get_ro(ftok_file_path, KEY_SHMEM_SIM_STATUS, &shmem_sim_status);

    id_sem_ctrl_utenti = sem_get(ftok_file_path, KEY_SEM_CTRL_UTENTI);
    id_sem_table_seats = sem_get(ftok_file_path, KEY_SEM_TABLE_SEATS);

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        id_sem_srvc_utenti[s] = sem_get(ftok_file_path, GET_SEM_SRVC_UTENTI_KEY(s));
    }

    id_mqueue_table_seats = mqueue_get(ftok_file_path, KEY_MQUEUE_TABLE_SEATS);

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        id_mqueue_utenti[s] = mqueue_get(ftok_file_path, GET_MQUEUE_UTENTI_KEY(s));
    }

    return 1;
}

void free_all_resources(void) {
    for(int i = 0; i < NUM_CATEGORIE_PIATTI; i++) {
        arraylist_free(&available_dishes[i]);
    }
}

void scegli_piatti(int menu_scelto[], TipoStazione filtro) {
    char log_output[LOG_BUF_SIZE];

    if(filtro == TS_NESSUNA) {
        for(int i = 0; i < NUM_CATEGORIE_PIATTI; i++) {
            menu_scelto[i] = CODICE_PIATTO_SCELTO;
        }

        // Probabilita' che prenda un dolce/caffe'
        if(!GENERA_PROBABILITA(PROB_PRENDI_CAFFE)) {
            menu_scelto[TS_CAFFE] = CODICE_PIATTO_NON_SCELTO;
        }

        snprintf(log_output, LOG_BUF_SIZE, "Menu' scelto --> - ");
    } else {
        snprintf(log_output, LOG_BUF_SIZE, "Cambio --> - ");
    }

    for(TipoStazione s = TS_PRIMI; s <= TS_CAFFE; s++) {
        // Salto le categorie che l'utente non ha voluto prendere
        if(menu_scelto[s] == CODICE_PIATTO_NON_SCELTO) {
            continue;
        }

        // Prima inizializzazione di array list
        if(!available_dishes[s]) {
            available_dishes[s] = arraylist_create(stazioni[s].num_piatti);
        }

        // Scelta del menu' intero (costruzione lista disponibilita')
        if(filtro == TS_NESSUNA) {
            arraylist_build(available_dishes[s], stazioni[s].num_piatti);
        }

        // Scelta del menu (scelta casuale in base alle disponibilita')
        if(filtro == TS_NESSUNA || filtro == s) {
            if(arraylist_length(available_dishes[s]) == 0) {
                menu_scelto[s] = CODICE_CATEGORIA_FINITA;
            } else {
                arraylist_random_choice(available_dishes[s], &menu_scelto[s]);
                arraylist_remove(available_dishes[s], menu_scelto[s]);
            }
        }

        // Costruzione del menu per la stampa (esclusione piatti categoria finita)
        if(menu_scelto[s] != CODICE_CATEGORIA_FINITA) {
            strconcat(log_output, stazioni[s].piatti[menu_scelto[s]], LOG_BUF_SIZE);
            strconcat(log_output, " - ", LOG_BUF_SIZE);
        }
    }

    LOG_USR("%s", log_output);
}

int send_request(int menu_scelto[], TipoStazione stazione) {
    UORequest request;

    // Costruzione richiesta
    request.user_pid = getpid();

    if(stazione == TS_CASSA) {
        for(int k = 0; k < NUM_CATEGORIE_PIATTI; k++) {
            if(menu_scelto[k] != CODICE_PIATTO_NON_SCELTO && menu_scelto[k] != CODICE_CATEGORIA_FINITA) {
                request.categorie_scelte[k] = 1;
            } else {
                request.categorie_scelte[k] = 0;
            }
        }
    } else {
        request.piatto = menu_scelto[stazione];
    }

    clock_gettime(CLOCK_REALTIME, &request.tempo_arrivo);

    LOG_USR("Mi metto in coda alla stazione %s!", STAZIONE_TO_STR(stazione));

    // Invio richiesta
    mqueue_send(id_mqueue_utenti[stazione], MQUEUE_PROT_PROCESSO_IN_ATTESA, &request, sizeof(UORequest));

    return 1;
}

// retcode_t aggiorna_statistiche(int *field, int step) {
//     retcode_t retcode = RET_SUCCESS;

//     shmerr_t shmerr;
//     do {
//         shmerr = shmem_read_lock(&stat, 1, sizeof(Statistiche), &shmem_stat);

//         switch(shmerr) {
//             case SHM_SUCCESS:
//                 break;
//             case SHM_SEM_INT_ERR:
//                 retcode = RET_INTERR;
//                 if(step == -1) LOG_ERROR("DEBUG", "Richiedo nuovamente accesso alle statistiche!");
//                 break;
//             default:
//                 LOG_ERROR("UTENTE", "Impossibile leggere le statistiche!");
//                 return RET_GENERIC_ERR;
//         }
//     } while(shmerr == SHM_SEM_INT_ERR);

//     (*field) += step;

//     if(shmem_write_release(&stat, 1, sizeof(Statistiche), &shmem_stat) != SHM_SUCCESS) {
//         LOG_ERROR("UTENTE", "Impossibile scrivere le statistiche!");
//         return RET_GENERIC_ERR;
//     }

//     return retcode;
// }

retcode_t receive_response(int menu_scelto[], TipoStazione stazione) {
    UOResponse response;

    mqueue_receive(id_mqueue_utenti[stazione], getpid(), &response, sizeof(UOResponse), NULL);

    if(response.sem_idx == CODICE_TERMINA_ATTESA_IN_CODA) {
        LOG_USR("La mensa sta chiudendo e non sono stato servito!");
        return RET_INTERR;
    }

    if(stazione != TS_CASSA && !response.available) {
        LOG_USR("Il piatto '%s' non e' disponibile, scelgo altro!", stazioni[stazione].piatti[menu_scelto[stazione]]);

        scegli_piatti(menu_scelto, stazione);

        if(menu_scelto[stazione] == CODICE_CATEGORIA_FINITA) {
            LOG_USR("Non ci sono piu' %s disponibili, rinuncio al piatto!", STAZIONE_TO_STR(stazione));

            // Condizione per lasciare la mensa se non ha trovato certi piatti
            if(stazione == TS_SECONDI && menu_scelto[TS_PRIMI] == CODICE_CATEGORIA_FINITA) {
                LOG_USR("Non ho potuto prendere nessun PRIMO e nessun SECONDO!");
                return RET_GIVE_UP;
            }

            return RET_SKIP_CATEGORY;
        }

        return RET_RETRY_CATEGORY;
    }

    // Sleep (simulazione dell'esecuzione dell'operazione)
    uint64_t tsleep = (uint64_t)genera_valore_intervallo(stazioni[stazione].tempo_medio_servizio, GET_PERCENT_AVG_SRVC(stazione)) * par_aux.n_nano_secs / 60ULL;
    sleep_ns(tsleep);

    // Libero il semaforo servizio utenti per liberare l'operatore
    if(sem_release(id_sem_srvc_utenti[stazione], response.sem_idx) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile rilasciare il semaforo servizio utenti stazione %s!", STAZIONE_TO_STR(stazione));
        return RET_GENERIC_ERR;
    }

    if(stazione == TS_CASSA) {
        LOG_USR("Ho pagato $ %.2f!", response.price);
    } else {
        LOG_USR("Ho preso il piatto '%s'!", stazioni[stazione].piatti[menu_scelto[stazione]]);
    }

    return RET_SUCCESS;
}

int consuma_pasto(int posto) {
    pid_t utente_in_attesa;
    long received_type;

    LOG_USR("Il posto %d e' libero!", posto + 1);

    uint64_t min_consumazione = (uint64_t)genera_valore_intervallo(NUM_MIN_CONSUMAZIONE_PASTO, PERCENT_CONSUMAZIONE_PASTO) * par_aux.n_nano_secs;
    sleep_ns(min_consumazione);

    LOG_USR("Ho finito di mangiare, lascio il tavolo %d!", posto + 1);

    if(mqueue_receive_nowait(id_mqueue_table_seats, -MQUEUE_PROT_PROCESSO_IN_ATTESA, &utente_in_attesa, sizeof(pid_t), &received_type) == MQUEUE_SUCCESS) {
        if(received_type != MQUEUE_PROT_TERMINA_RICEZIONE) {
            mqueue_send(id_mqueue_table_seats, utente_in_attesa, &posto, sizeof(int));
        }
    }

    sem_release(id_sem_table_seats, posto);

    return 1;
}

retcode_t trova_posto_tavolo(void) {
    LOG_USR("Mi metto in coda per i tavoli!");

    for(int i = 0; i < par_aux.nof_table_seats; i++) {
        if(sem_lock_nowait(id_sem_table_seats, i) == SEM_SUCCESS) {
            return consuma_pasto(i) ? RET_SUCCESS : RET_GENERIC_ERR;
        }
    }

    int posto;

    mqueue_send(id_mqueue_table_seats, MQUEUE_PROT_PROCESSO_IN_ATTESA, &(pid_t){getpid()}, sizeof(pid_t));

    mqueue_receive(id_mqueue_table_seats, getpid(), &posto, sizeof(int), NULL);

    if(posto == CODICE_TERMINA_ATTESA_IN_CODA) {
        LOG_USR("La mensa sta chiudendo e non sono riuscito a mangiare!");
        return RET_INTERR;
    }

    sem_lock(id_sem_table_seats, posto);

    return consuma_pasto(posto) ? RET_SUCCESS : RET_GENERIC_ERR;
}

int main(int argc, char *argv[]) {
    atexit(free_all_resources);

    srand(time(NULL) ^ getpid());

    if(argc != ARG_COUNT_UTENTE) {
        LOG_ERROR("UTENTE", "Numero di argomenti errato! SINOSSI -> %s <file_chiave>", argv[0]);
        exit(EXIT_FAILURE);
    }

    ftok_file_path = argv[1];

    if(!load_ipc_resources()) {
        exit(EXIT_FAILURE);
    }

    if(sem_lock(id_sem_ctrl_utenti, 0) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile bloccare il semaforo controllo utenti!");
        exit(EXIT_FAILURE);
    }

    LOG_USR("Utente inizializzato!");
    raise(SIGSTOP);

    for(;;) {
        int stato_simulazione;

        sem_lock(id_sem_ctrl_utenti, 0);
        shmem_read(&stato_simulazione, &shmem_sim_status);

        if(stato_simulazione == SIM_STATUS_END_SIM) {
            break;
        }

        if(stato_simulazione == SIM_STATUS_END_DAY) {
            continue;
        }

        if(stato_simulazione == SIM_STATUS_CLOSE) {
            continue;
        }

        if(stato_simulazione == SIM_STATUS_START_DAY) {
            continue;
        }

        // stato_simulazione == SIM_STATUS_OPEN
        LOG_USR("Entro nella mensa!");

        int utente_servito;
        int menu_scelto[NUM_CATEGORIE_PIATTI];

        scegli_piatti(menu_scelto, TS_NESSUNA);

        TipoStazione stazione = TS_PRIMI;
        while(stazione <= TS_CASSA && stato_simulazione == SIM_STATUS_OPEN) {
            // L'utente ha deciso di non prendere il piatto della categoria
            if(stazione != TS_CASSA && menu_scelto[stazione] == CODICE_PIATTO_NON_SCELTO) {
                stazione++;
                continue;
            }

            if(!send_request(menu_scelto, stazione)) {
                termina_processo();
            }

            switch(receive_response(menu_scelto, stazione)) {
                case RET_SUCCESS:
                    if(stazione == TS_CASSA) {
                        utente_servito = 1;
                    }
                    break;
                case RET_INTERR:
                    utente_servito = 0;
                    stazione = TS_NESSUNA;
                    break;
                case RET_RETRY_CATEGORY:
                    stazione--;
                    break;
                case RET_SKIP_CATEGORY:
                    break;
                case RET_GIVE_UP:
                    utente_servito = 0;
                    stazione = TS_NESSUNA;
                    break;
                default:
                    termina_processo();
            }

            // Controllo di sicurezza sul cambiamento dello stato della simulazione
            shmem_read(&stato_simulazione, &shmem_sim_status);

            stazione++;
        }

        if(!utente_servito) {
            continue;
        }

        if(stato_simulazione != SIM_STATUS_OPEN) {
            LOG_USR("La mensa sta chiudendo e non sono arrivato ai tavoli!");
            continue;
        }

        switch(trova_posto_tavolo()) {
            case RET_SUCCESS:
                break;
            case RET_INTERR:
                // Rinuncia al pasto (non ha trovato posto a tavola)
                break;
            default:
                termina_processo();
        }
    }

    if(sem_lock(id_sem_ctrl_utenti, 0) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile bloccare il semaforo controllo utenti!");
        exit(EXIT_FAILURE);
    }

    //LOG_USR("Sono stato terminato correttamente!");

    return EXIT_SUCCESS;
}
