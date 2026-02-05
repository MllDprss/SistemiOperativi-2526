#define _GNU_SOURCE

#include <utility.h>
#include <stazione_distribuzione.h>

#include <ipc/shared_memory.h>
#include <ipc/semaphores.h>
#include <ipc/message_queue.h>

#include <array_list.h>

// --- MACRO PER UTENTE ---
#define CODICE_PIATTO_SCELTO -1
#define CODICE_PIATTO_NON_SCELTO -2
#define CODICE_CATEGORIA_FINITA -3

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
int id_sem_sim_status                              = -1;
int id_sem_ctrl_utenti                             = -1;
int id_sem_table_seats                             = -1;
int id_sem_srvc_utenti[NUM_STAZIONI_DISTRIBUZIONE] = {-1, -1, -1, -1};

// Id delle code messaggi
int id_mqueue_comunicazioni_resp                      = -1;
int id_mqueue_ticket_utenti                           = -1;
int id_mqueue_table_seats                             = -1;
int id_mqueue_srvc_utenti[NUM_STAZIONI_DISTRIBUZIONE] = {-1, -1, -1, -1};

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
    MCPRequest request = {
        .type = MCP_TYP_PROC_INT,
        .client = getpid(),
        .payload = 0
    };

    mqueue_send(id_mqueue_comunicazioni_resp, request.type, &request, sizeof(MCPRequest));
    exit(EXIT_FAILURE);
}

int load_ipc_resources(void) {
    shmem_get(ftok_file_path, KEY_SHMEM_STATISTICHE, &shmem_statistiche);

    shmem_get_ro(ftok_file_path, KEY_SHMEM_STAZIONI, &shmem_stazioni);
    shmem_read(stazioni, &shmem_stazioni);

    shmem_get_ro(ftok_file_path, KEY_SHMEM_PARAMETRI_AUSILIARI, &shmem_par_aux);
    shmem_read(&par_aux, &shmem_par_aux);

    shmem_get_ro(ftok_file_path, KEY_SHMEM_SIM_STATUS, &shmem_sim_status);

    id_sem_sim_status = sem_get(ftok_file_path, KEY_SEM_SIM_STATUS);
    id_sem_ctrl_utenti = sem_get(ftok_file_path, KEY_SEM_CTRL_UTENTI);
    id_sem_table_seats = sem_get(ftok_file_path, KEY_SEM_TABLE_SEATS);

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        id_sem_srvc_utenti[s] = sem_get(ftok_file_path, GET_SEM_SRVC_UTENTI_KEY(s));
    }

    id_mqueue_comunicazioni_resp = mqueue_get(ftok_file_path, KEY_MQUEUE_COMUNICAZIONI_RESP);
    id_mqueue_ticket_utenti = mqueue_get(ftok_file_path, KEY_MQUEUE_TICKET_UTENTI);
    id_mqueue_table_seats = mqueue_get(ftok_file_path, KEY_MQUEUE_TABLE_SEATS);

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        id_mqueue_srvc_utenti[s] = mqueue_get(ftok_file_path, GET_MQUEUE_SRVC_UTENTI_KEY(s));
    }

    return 1;
}

void free_all_resources(void) {
    for(int i = 0; i < NUM_CATEGORIE_PIATTI; i++) {
        arraylist_free(&available_dishes[i]);
    }
}

int controlla_stato_simulazione(int *stato_simulazione) {
    if(shmem_read(stato_simulazione, &shmem_sim_status) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile leggere dalla memoria condivisa dello stato della simulazione!");
        return 0;
    }

    return 1;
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
    SIPRequest request = {
        .type = SIP_TYP_PROC_WAIT,
        .client = getpid(),
        .payload = 0 // Lasciare a 0
    };

    if(stazione == TS_CASSA) {
        // Ambiguo debug error
        if(menu_scelto[TS_PRIMI] >= 0) {
            request.payload = SIP_BW_CHOOSE_CAT(request.payload, SIP_BW_FIRST_CAT);
        }
        if(menu_scelto[TS_SECONDI] >= 0) {
            request.payload = SIP_BW_CHOOSE_CAT(request.payload, SIP_BW_SECOND_CAT);
        }
        if(menu_scelto[TS_CAFFE] >= 0) {
            request.payload = SIP_BW_CHOOSE_CAT(request.payload, SIP_BW_COFFEE_CAT);
        }
    } else {
        request.payload = menu_scelto[stazione];
    }

    //clock_gettime(CLOCK_REALTIME, &request.tempo_arrivo);

    LOG_USR("Mi metto in coda alla stazione %s!", STAZIONE_TO_STR(stazione));

    // Invio richiesta
    if(mqueue_send(id_mqueue_srvc_utenti[stazione], request.type, &request, sizeof(SIPRequest)) != MQUEUE_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile inviare messaggi nella coda servizio UTENTI della stazione %s!", STAZIONE_TO_STR(stazione));
        return 0;
    }

    return 1;
}

retcode_t receive_response(int menu_scelto[], TipoStazione stazione) {
    SIPResponse response;

    int stato_simulazione = 0;
    if(!controlla_stato_simulazione(&stato_simulazione)) {
        return RET_GENERIC_ERR;
    }

    if(stato_simulazione != SIM_STATUS_OPEN) {
        return RET_INTERR;
    }

    if(mqueue_receive(id_mqueue_srvc_utenti[stazione], getpid(), &response, sizeof(SIPResponse)) != MQUEUE_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile ricevere messaggi dalla coda servizio UTENTI della stazione %s!", STAZIONE_TO_STR(stazione));
        return RET_GENERIC_ERR;
    }

    // Controllo se il RESPONSABILE congeda l'UTENTE
    if(response.status_code == SIP_CODE_STOP_WAIT) {
        return RET_INTERR;
    }

    // Gestione piatto non disponibile
    if(response.status_code == SIP_CODE_FINISHED) {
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

    // Libero il semaforo servizio UTENTI per liberare l'OPERATORE
    if(sem_lock(id_sem_srvc_utenti[stazione], response.i_sem) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile bloccare il semaforo servizio UTENTI stazione %s!", STAZIONE_TO_STR(stazione));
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
    TNPRequest request;
    TNPResponse response;

    LOG_USR("Il posto %d e' libero!", posto + 1);

    // Simulazione tempo consumazione pasto
    uint64_t min_consumazione = (uint64_t)genera_valore_intervallo(NUM_MIN_CONSUMAZIONE_PASTO, PERCENT_CONSUMAZIONE_PASTO) * par_aux.n_nano_secs;
    sleep_ns(min_consumazione);

    LOG_USR("Ho finito di mangiare, lascio il tavolo %d!", posto + 1);

    switch(mqueue_receive_nowait(id_mqueue_table_seats, -TNP_TYP_PROC_WAIT, &request, sizeof(TNPRequest))) {
        case MQUEUE_SUCCESS:
            // Controllo se il RESPONSABILE ordina di non avvisare altri UTENTI
            if(request.type == TNP_TYP_INT_RECV) {
                break;
            }

            response = (TNPResponse) {
                .type = request.client,
                .server = getpid(),
                .status_code = TNP_CODE_AVAILABLE,
                .i_sem = posto
            };

            if(mqueue_send(id_mqueue_table_seats, response.type, &response, sizeof(TNPResponse)) != MQUEUE_SUCCESS) {
                LOG_ERROR("UTENTE", "Impossibile inviare messaggi nella coda dei tavoli!");
                return 0;
            }
            break;

        case MQUEUE_EMPTY_ERR:
            break;

        default:
            LOG_ERROR("UTENTE", "Impossibile ricevere messaggi dalla coda dei tavoli!");
            return 0;
    }

    if(sem_release(id_sem_table_seats, posto) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile rilasciare il semaforo del tavolo %d!", posto + 1);
        return 0;
    }

    return 1;
}

retcode_t trova_posto_tavolo(void) {
    TNPRequest request;
    TNPResponse response;

    // Controllo se il RESPONSABILE congeda l'UTENTE
    switch(mqueue_receive_nowait(id_mqueue_table_seats, TNP_TYP_INT_RECV, &response, sizeof(response))) {
        case MQUEUE_SUCCESS:
            LOG_USR("La mensa sta chiudendo e non sono riuscito a mangiare!");
            return RET_INTERR;
        case MQUEUE_EMPTY_ERR:
            LOG_USR("Mi metto in coda per i tavoli!");
            break;
        default:
            LOG_ERROR("UTENTE", "Impossibile ricevere messaggi dalla coda dei tavoli!");
            return RET_GENERIC_ERR;
    }

    // Controllo se un tavolo è libero
    for(int i = 0; i < par_aux.nof_table_seats; i++) {
        switch(sem_lock_nowait(id_sem_table_seats, i)) {
            case SEM_SUCCESS:
                return consuma_pasto(i) ? RET_SUCCESS : RET_GENERIC_ERR;
            case SEM_ZERO_VAL_ERR:
                break;
            default:
                LOG_ERROR("UTENTE", "Impossibile bloccare il semaforo del tavolo %d", i + 1);
                return RET_GENERIC_ERR;
        }
    }

    // Nessun tavolo libero, invio richiesta
    request = (TNPRequest){
        .type = TNP_TYP_PROC_WAIT,
        .client = getpid(),
        .payload = 0,
    };

    if(mqueue_send(id_mqueue_table_seats, request.type, &request, sizeof(TNPRequest)) != MQUEUE_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile inviare messaggi nella coda dei tavoli!");
        return RET_GENERIC_ERR;
    }

    // Attendo risposta
    int stato_simulazione = 0;
    if(!controlla_stato_simulazione(&stato_simulazione)) {
        return RET_GENERIC_ERR;
    }

    if(stato_simulazione != SIM_STATUS_OPEN) {
        return RET_INTERR;
    }

    if(mqueue_receive(id_mqueue_table_seats, getpid(), &response, sizeof(TNPResponse)) != MQUEUE_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile ricevere messaggi dalla coda dei tavoli!");
        return RET_GENERIC_ERR;
    }

    // Controllo se il RESPONSABILE congeda l'UTENTE
    if(response.status_code == TNP_CODE_STOP_WAIT) {
        LOG_USR("La mensa sta chiudendo e non sono riuscito a mangiare!");
        return RET_INTERR;
    }

    // Tavolo disponibile
    if(sem_lock(id_sem_table_seats, response.i_sem) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile bloccare il semaforo del tavolo %d!", response.i_sem + 1);
        return RET_GENERIC_ERR;
    }

    return consuma_pasto(response.i_sem) ? RET_SUCCESS : RET_GENERIC_ERR;
}

int main(int argc, char *argv[]) {
    atexit(free_all_resources);

    // Magari gestire segnali???

    // Rendo stdout non bufferizzato
    setvbuf(stdout, NULL, _IONBF, 0);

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

    LOG_USR("Sono stato inizializzato correttamente!");

    int lavoro_svolto = 0;
    int stato_simulazione = SIM_STATUS_INIT_RESPONSABILE;
    while(stato_simulazione != SIM_STATUS_END_SIM) {
        // In attesa del nuovo stato
        if(sem_lock(id_sem_sim_status, IDX_SEGNALA_UTENTI) != SEM_SUCCESS) {
            LOG_ERROR("UTENTE", "Impossibile bloccare il semaforo dello stato della simulazione!");
            termina_processo();
        }

        if(!controlla_stato_simulazione(&stato_simulazione)) {
            termina_processo();
        }

        if(stato_simulazione != SIM_STATUS_OPEN || lavoro_svolto) {
            continue;
        }

        lavoro_svolto = 1;

        LOG_USR("Entro nella mensa!");

        int utente_servito = 0;
        int menu_scelto[NUM_CATEGORIE_PIATTI];

        scegli_piatti(menu_scelto, TS_NESSUNA);

        TipoStazione stazione = TS_PRIMI;
        while(stazione <= TS_CASSA) {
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

            stazione++;
        }

        if(!utente_servito) {
            LOG_USR("La mensa sta chiudendo e non sono stato servito!");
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

    LOG_USR("Sono stato terminato correttamente!");

    return EXIT_SUCCESS;
}
