#define _GNU_SOURCE

#include <utility.h>
#include <stazione_distribuzione.h>

#include <ipc/message_queue.h>
#include <ipc/semaphores.h>
#include <ipc/shared_memory.h>

#include <array_list.h>

void strconcat(char *dst, const char *src, size_t n) {
    if (!dst || !src || n == 0) {
        return;
    }

    // Usa strnlen per evitare overflow se dst non è terminato
    size_t dst_len = strnlen(dst, n);
    
    // Se dst è già pieno o corrotto, non fare nulla
    if (dst_len >= n - 1) {
        return;
    }

    size_t src_len = strlen(src);
    size_t space_available = n - dst_len - 1;  // -1 per '\0'

    // Se src non entra, non concatenare nulla
    if (src_len > space_available) {
        return;
    }

    // Usa strncat per sicurezza (anche se abbiamo già controllato)
    strncat(dst, src, space_available);
}

// --- GLOBALI ---
volatile int stato_simulazione = -1;

char *ftok_file_path = NULL;

Stazione stazioni[NUM_STAZIONI_DISTRIBUZIONE];

ArrayList *available_dishes[NUM_CATEGORIE_PIATTI] = {NULL, NULL, NULL, NULL};

AuxParams aux_pars;

Statistiche stat;

// --- RISORSE IPC ---
shmem_seg shmem_stazioni = {-1, (void *)-1, 0, -1};
shmem_seg shmem_sstatus = {-1, (void *)-1, 0, -1};
shmem_seg shmem_aux_par = {-1, (void *)-1, 0, -1};
shmem_seg shmem_stat = {-1, (void *)-1, 0, -1};

int id_mqueue_utenti[NUM_STAZIONI_DISTRIBUZIONE] = {-1, -1, -1, -1};
int id_mqueue_tavoli = -1;

int id_sem_ctrl_utenti = -1;
int id_sem_srvc_utenti = -1;
int id_sem_tavoli = -1;

// --- ENUM CODICI DI RITORNO ---
typedef enum {
    RET_SUCCESS = 0,    // Nessun errore
    RET_RETRY_CATEGORY, // L'utente ha scelto un altro piatto della stessa categoria
    RET_SKIP_CATEGORY,  // L'utente non ha piu' trovato piatti della categoria
    RET_GIVE_UP,        // L'utente non ha trovato piatti delle categoria PRIMI e SECONDI, o mensa sta chiudendo
    RET_GENERIC_ERR     // Errore generico (non dovuto a stati previsti nella simulazione)
} retcode_t;

// --- FUNZIONI ---
void termina_processo(void) {
    kill(getppid(), SIG_FIGLIO_INT);
    exit(EXIT_FAILURE);
}

void signal_handler(int sig) {
    (void)sig; // Rimuove i warning di "variabile inutilizzata".

    // Qui verifico solo != SHM_SUCCESS in quanto non può verificarsi SHM_INT_ERR (causato da SIGUSR1 e 2)
    if(shmem_read((void *)&stato_simulazione, 1, sizeof(int), &shmem_sstatus) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile leggere dalla memoria condivisa dello stato della simulazione!");
        termina_processo();
    }

    if(stato_simulazione == SSTATUS_END_DAY) {
        switch(sem_lock_nowait(id_sem_ctrl_utenti, 0)) {
            case SEM_SUCCESS:
                break;
            case SEM_ZERO_VAL_ERR:
                break;
            default:
                LOG_ERROR("UTENTE", "Impossibile bloccare il semaforo controllo utenti!");
                termina_processo();
        }
    }
}

int load_ipc_resources(void) {
    // Qui verifico solo != SHM_SUCCESS in quanto non può verificarsi SHM_INT_ERR (causato da SIGUSR1 e 2)

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        id_mqueue_utenti[s] = mqueue_get(ftok_file_path, GET_MQUEUE_UTENTI_FTOK_ID(s));
        if(id_mqueue_utenti[s] == -1) {
            LOG_ERROR("UTENTE", "Impossibile ottenere la coda servizio utenti della stazione %s!", STAZIONE_TO_STR(s));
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

    if(shmem_get(ftok_file_path, ID_SHMEM_STAT, &shmem_stat) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile ottenere la memoria delle statistiche!");
        return 0;
    }

    return 1;
}

void free_all_resources(void) {
    arraylist_free(&available_dishes[TS_PRIMI]);
    arraylist_free(&available_dishes[TS_SECONDI]);
}

void scegli_piatti(int menu_scelto[], FiltroPiatto filtro) {
    char log_output[LOG_BUF_SIZE]; snprintf(log_output, LOG_BUF_SIZE, "Menu' scelto --> - ");

    if(filtro == FP_TUTTI) {
        for(int k = 0; k < NUM_CATEGORIE_PIATTI; k++) {
            menu_scelto[k] = CODICE_PIATTO_NON_SCELTO;
        }

        if(GENERA_PROBABILITA(PROB_PRENDI_DESSERT)) {
            // Probabilita' che prenda un dessert
            if(GENERA_PROBABILITA(PROB_PRENDI_CAFFE)) {
                // Sceglie il caffe'
                menu_scelto[FP_CAFFE] = 0; // valore dummy per indicare che ha scelto il caffe'
            } else {
                // Sceglie il dolce
                menu_scelto[FP_DOLCE] = 0; // valore dummy per indicare che ha scelto il dolce
            }
        }
    }

    for(TipoStazione s = TS_PRIMI; s <= TS_DESSERT; s++) {
        int num_piatti;
        char (*piatti)[MAX_LINE_LEN];
        FiltroPiatto categoria = FP_TUTTI;

        // Scelta array nomi piatti, num massimo piatti, categoria piatto list in base alla stazione
        switch(s) {
            case TS_PRIMI:
                num_piatti = stazioni[TS_PRIMI].num_piatti;
                piatti = stazioni[TS_PRIMI].piatti;
                categoria = FP_PRIMO;
                break;
            case TS_SECONDI:
                num_piatti = stazioni[TS_SECONDI].num_piatti;
                piatti = stazioni[TS_SECONDI].piatti;
                categoria = FP_SECONDO;
                break;
            case TS_DESSERT:
                if(menu_scelto[FP_CAFFE] != CODICE_PIATTO_NON_SCELTO) {
                    num_piatti = stazioni[TS_DESSERT].num_caffe;
                    piatti = stazioni[TS_DESSERT].caffe;
                    categoria = FP_CAFFE;
                } else if(menu_scelto[FP_DOLCE] != CODICE_PIATTO_NON_SCELTO) {
                    num_piatti = stazioni[TS_DESSERT].num_dolci;
                    piatti = stazioni[TS_DESSERT].dolci;
                    categoria = FP_DOLCE;
                } else {
                    continue;
                }
                break;
            default:
                break;
        }

        // Prima inizializzazione di array list
        if(!available_dishes[categoria]) {
            available_dishes[categoria] = arraylist_create(num_piatti);
        }

        // Scelta del menu' intero (costruzione lista disponibilita')
        if(filtro == FP_TUTTI) {
            arraylist_build(available_dishes[categoria], num_piatti);
        }

        // Scelta del menu (scelta casuale in base alle disponibilita')
        if(filtro == FP_TUTTI || filtro == categoria) {
            if(arraylist_length(available_dishes[categoria]) == 0) {
                menu_scelto[categoria] = CODICE_CATEGORIA_FINITA;
            } else {
                arraylist_random_choice(available_dishes[categoria], &menu_scelto[categoria]);
                arraylist_remove(available_dishes[categoria], menu_scelto[categoria]);
            }
        }

        if(menu_scelto[categoria] != CODICE_PIATTO_NON_SCELTO && menu_scelto[categoria] != CODICE_CATEGORIA_FINITA) {
            strconcat(log_output, piatti[menu_scelto[categoria]], LOG_BUF_SIZE);
            strconcat(log_output, " - ", LOG_BUF_SIZE);
        }
    }

    // Stampo solo se ha scelto l'intero menu' o almeno un piatto nuovo
    if(!strequals(log_output, "Menu' scelto --> - ")) {
        LOG_USR("%s", log_output);
    }
}

FiltroPiatto get_filtro_from_stazione(TipoStazione s, const UserRequest *request) {
    FiltroPiatto f = FP_NESSUNO;

    switch(s) {
        case TS_PRIMI:
            if(request->menu[FP_PRIMO] != CODICE_PIATTO_NON_SCELTO) {
                f = FP_PRIMO;
            }
            break;
        case TS_SECONDI:
            if(request->menu[FP_SECONDO] != CODICE_PIATTO_NON_SCELTO) {
                f = FP_SECONDO;
            }
            break;
        case TS_DESSERT:
            if(request->menu[FP_DOLCE] != CODICE_PIATTO_NON_SCELTO) {
                f = FP_DOLCE;
            } else if(request->menu[FP_CAFFE] != CODICE_PIATTO_NON_SCELTO) {
                f = FP_CAFFE;
            }
            break;
        case TS_CASSA:
            f = FP_TUTTI;
            break;
        default:
            f = FP_NESSUNO;
    }

    return f;
}

int send_request(UserRequest *request, TipoStazione stazione) {
    // Selezione del filtro categoria piatto da passare all'operatore
    // se filter != FP_NESSUNO sempre, altrimenti non viene chiamata la funzione
    FiltroPiatto filter = get_filtro_from_stazione(stazione, request);

    request->user_pid = getpid();
    request->filter = filter;
    clock_gettime(CLOCK_REALTIME, &request->tempo_arrivo);

    LOG_USR("Mi metto in coda alla stazione %s!", STAZIONE_TO_STR(stazione));

    if(mqueue_send(id_mqueue_utenti[stazione], MQUEUE_TYPE_STD_USER_ARRIVED, request, sizeof(UserRequest)) != MQUEUE_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile inviare la richiesta nella coda messaggi della stazione %s!", STAZIONE_TO_STR(stazione));
        return 0;
    }

    return 1;
}

retcode_t receive_response(OperatorResponse *response, UserRequest *request, TipoStazione stazione) {
    if(sem_release(id_sem_ctrl_utenti, 0) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile incrementare il semaforo controllo UTENTI!");
        return RET_GENERIC_ERR;
    }

    // Qui verifico sia MQUEUE_GENERIC_ERR sia MQUEUE_INT_ERR (causato da SIGUSR1, interrompe la receive)
    switch(mqueue_receive(id_mqueue_utenti[stazione], getpid(), response, sizeof(OperatorResponse))) {
        case MQUEUE_SUCCESS:
            break;
        case MQUEUE_INT_ERR:
            LOG_USR("La mensa sta chiudendo e non sono stato servito!");
            return RET_GIVE_UP;
        default:
            LOG_ERROR("UTENTE", "Impossibile ricevere risposta dalla coda messaggi della stazione %s!", STAZIONE_TO_STR(stazione));
            return RET_GENERIC_ERR;
    }

    if(sem_lock(id_sem_ctrl_utenti, 0) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "debug receive Impossibile decrementare il semaforo controllo UTENTI!");
        return RET_GENERIC_ERR;
    }

    char *piatto = NULL;

    if(stazione != TS_CASSA) {
        // Ricevuta risposta da altra stazione
        FiltroPiatto categoria = request->filter;

        switch(stazione) {
            case TS_PRIMI:
                piatto = stazioni[stazione].piatti[request->menu[categoria]];
                break;
            case TS_SECONDI:
                piatto = stazioni[stazione].piatti[request->menu[categoria]];
                break;
            case TS_DESSERT:
                if(categoria == FP_DOLCE) {
                    piatto = stazioni[stazione].dolci[request->menu[categoria]];
                } else {
                    piatto = stazioni[stazione].caffe[request->menu[categoria]];
                }
                break;
            default:
                break;
        }

        if(!response->available) {
            LOG_USR("Il piatto '%s' non e' disponibile, scelgo altro!", piatto);

            scegli_piatti(request->menu, categoria);

            if(request->menu[categoria] == CODICE_CATEGORIA_FINITA) {
                LOG_USR("Non ci sono piu' %s disponibili, rinuncio al piatto!", CATEGORIA_TO_STR(categoria));

                // Condizione per lasciare la mensa se non ha trovato certi piatti
                if(stazione == TS_SECONDI && request->menu[FP_PRIMO] == CODICE_CATEGORIA_FINITA) {
                    LOG_USR("Non ho potuto prendere nessun PRIMO e nessun SECONDO!");
                    return RET_GIVE_UP;
                }

                return RET_SKIP_CATEGORY;
            }

            return RET_RETRY_CATEGORY;
        }
    }

    // Sleep (simulazione dell'esecuzione dell'operazione)
    int tsleep = genera_valore_intervallo(stazioni[stazione].tempo_medio_servizio, GET_PERCENT_AVG_SRVC(stazione));
    sleep_ns((time_t)tsleep);

    // Ottengo e libero il semaforo servizio utenti per liberare l'operatore
    id_sem_srvc_utenti = sem_get(ftok_file_path, GET_SEM_SRVC_UTENTI_FTOK_ID(stazione));
    if(id_sem_srvc_utenti == -1) {
        LOG_ERROR("UTENTE", "Impossibile ottenere il semaforo del servizio utenti della stazione %s!", STAZIONE_TO_STR(stazione));
        return RET_GENERIC_ERR;
    }
    if(sem_release(id_sem_srvc_utenti, response->sem_idx) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile rilasciare il semaforo servizio utenti stazione %s!", STAZIONE_TO_STR(stazione));
        return RET_GENERIC_ERR;
    }

    if(stazione == TS_CASSA) {
        LOG_USR("Ho pagato $ %.2f!", response->price);
    } else {
        LOG_USR("Ho preso il piatto '%s'!", piatto);
    }

    return RET_SUCCESS;
}

int consuma_pasto(int posto) {
    time_t min_consumazione =  genera_valore_intervallo(NUM_MIN_CONSUMAZIONE_PASTO, PERCENT_CONSUMAZIONE_PASTO) * aux_pars.n_nano_secs;
    sleep_ns(min_consumazione);

    LOG_USR("Ho finito di mangiare, lascio il tavolo %d!", posto + 1);

    // Lascia libero il posto
    if(sem_release(id_sem_tavoli, posto) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile rilasciare il posto a tavola!");
        return 0;
    }

    // Avvisa gli utenti che un posto e' libero
    if(mqueue_send(id_mqueue_tavoli, MQUEUE_TYPE_POSTO_TAVOLO_DISPONIBILE, &posto, sizeof(int)) != MQUEUE_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile inviare messaggi nella coda dei tavoli!");
        return 0;
    }

    return 1;
}

retcode_t trova_posto_tavola(void) {
    LOG_USR("Cerco un posto a tavola!");

    int posto = 0;
    while(posto < aux_pars.nof_table_seats) {
        switch(sem_lock_nowait(id_sem_tavoli, posto)) {
            case SEM_SUCCESS:
                LOG_USR("Ho trovato il posto %d a tavola!", posto + 1);
                return consuma_pasto(posto) ? RET_SUCCESS : RET_GENERIC_ERR;
            case SEM_ZERO_VAL_ERR:
                break;
            default:
                LOG_ERROR("UTENTE", "Impossibile bloccare il semaforo dei tavoli!");
                return RET_GENERIC_ERR;
        }

        posto++;
    }

    LOG_USR("Non ci sono posti liberi, attendo!");

    if(sem_release(id_sem_ctrl_utenti, 0) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile incrementare il semaforo controllo UTENTI!");
        return RET_GENERIC_ERR;
    }

    switch(mqueue_receive(id_mqueue_tavoli, MQUEUE_TYPE_POSTO_TAVOLO_DISPONIBILE, &posto, sizeof(int))) {
        case MQUEUE_SUCCESS:
            break;
        case MQUEUE_INT_ERR:
            LOG_USR("La mensa sta chiudendo e non sono riuscito a consumare il pasto!");
            return RET_GIVE_UP;
        default:
            LOG_ERROR("UTENTE", "Impossibile ricevere messaggi dalla coda dei posti tavoli!");
            return RET_GENERIC_ERR;
    }

    if(sem_lock(id_sem_ctrl_utenti, 0) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "debug trova Impossibile decrementare il semaforo controllo UTENTI!");
        return RET_GENERIC_ERR;
    }

    LOG_USR("Si e' liberato il posto %d a tavola!", posto + 1);

    return consuma_pasto(posto) ? RET_SUCCESS : RET_GENERIC_ERR;
}

int aggiorna_statistiche(int *field) {
    shmerr_t shmerr;
    do {
        shmerr = shmem_read_lock(&stat, 1, sizeof(Statistiche), &shmem_stat);

        switch(shmerr) {
            case SHM_SUCCESS:
                break;
            case SHM_SEM_INT_ERR:
                LOG_ERROR("DEBUG", "Richiedo nuovamente accesso alle statistiche!");
                break;
            default:
                LOG_ERROR("UTENTE", "Impossibile leggere le statistiche!");
                return 0;
        }
    } while(shmerr == SHM_SEM_INT_ERR);

    (*field)++;

    if(shmem_write_release(&stat, 1, sizeof(Statistiche), &shmem_stat) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile scrivere le statistiche!");
        return 0;
    }

    return 1;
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

            scegli_piatti(request.menu, FP_TUTTI);

            int servito = 1;
            TipoStazione stazione = TS_PRIMI;
            while(stazione <= TS_CASSA) {
                FiltroPiatto filtro = get_filtro_from_stazione(stazione, &request);

                // L'utente ha deciso di non prendere il piatto della categoria
                if(filtro == FP_NESSUNO) {
                    stazione++;
                    continue;
                }

                if(!send_request(&request, stazione)) {
                    termina_processo();
                }

                switch(receive_response(&response, &request, stazione)) {
                    case RET_SUCCESS:
                        break;
                    case RET_GIVE_UP:
                        servito = 0;
                        stazione = TS_NESSUNA;
                        continue;
                    case RET_SKIP_CATEGORY:
                        stazione++;
                        continue;
                    case RET_RETRY_CATEGORY:
                        continue;
                    default:
                        termina_processo();
                }

                stazione++;
            }

            if(!servito) {
                // Aggiorno le statistiche dei non serviti
                if(!aggiorna_statistiche(&stat.num_utenti_non_serviti_day)) {
                    termina_processo();
                }
                continue;
            }

            switch(trova_posto_tavola()) {
                case RET_SUCCESS:
                    break;
                case RET_GIVE_UP:
                    // Aggiorno le statistiche di quelli che rinunciano
                    if(!aggiorna_statistiche(&stat.num_utenti_rinuncia_day)) {
                        termina_processo();
                    }
                    break;
                default:
                    termina_processo();
            }

            // Aggiorno le statistiche dei serviti
            if(!aggiorna_statistiche(&stat.num_utenti_serviti_day)) {
                termina_processo();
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
