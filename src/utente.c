#define _GNU_SOURCE

#include <utility.h>
#include <stazione_distribuzione.h>

#include <ipc/shared_memory.h>
#include <ipc/semaphores.h>
#include <ipc/message_queue.h>

#include <array_list.h>

// --- MACRO PER UTENTE ---
#define CODICE_PIATTO_SCELTO      0
#define CODICE_PIATTO_NON_SCELTO -1
#define CODICE_CATEGORIA_FINITA  -2

// --- GLOBALI ---
static char *ftok_file_path = NULL;

static Stazione stazioni[NUM_STAZIONI_DISTRIBUZIONE];
static ArrayList *available_dishes[NUM_CATEGORIE_PIATTI] = {NULL, NULL, NULL};
static ArrayList *staz_da_visitare = NULL;

static int flag_ticket = 0;

static AuxParams par_aux;

static Statistiche stat;

// --- RISORSE IPC ---
// Segmenti di memoria condivisa
shmem_seg shmem_statistiche = EMPTY_SHMEM_SEG;
shmem_seg shmem_stazioni    = EMPTY_SHMEM_SEG;
shmem_seg shmem_par_aux     = EMPTY_SHMEM_SEG;
shmem_seg shmem_sim_status  = EMPTY_SHMEM_SEG;

// Id dei semafori
int id_sem_stdout                                  = -1;
int id_sem_sim_status                              = -1;
int id_sem_ctrl_utenti                             = -1;
int id_sem_ticket_utenti                           = -1;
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
    RET_INTERR,         // L'utente era/stava per entrare in coda e la mensa è stata chiusa
    RET_RETRY_CATEGORY, // L'utente deve scegliere un altro piatto della stessa categoria
    RET_SKIP_CATEGORY,  // L'utente non può più scegliere piatti della categoria
    RET_GIVE_UP,        // L'utente non ha trovato piatti delle categoria PRIMI e SECONDI
    RET_GENERIC_ERR     // Errore generico (non dovuto a stati previsti nella simulazione)
} retcode_t;

// --- FUNZIONI ---
// Comunica al RESPONSABILE la terminazione inaspettata
void termina_processo(void) {
    MCPRequest request = {
        .type = MCP_TYP_PROC_INT,
        .client = getpid(),
        .payload = 0
    };

    mqueue_send(id_mqueue_comunicazioni_resp, request.type, &request, sizeof(MCPRequest));
    exit(EXIT_FAILURE);
}

// Funzione wrapper per handle_signal()
void signal_handler(int sig) {
    if(sig != SIGTERM) {
        termina_processo();
    }

    exit(EXIT_SUCCESS);
}

// Carica le risorse IPC utili al processo UTENTE
int load_ipc_resources(void) {
    // -- SEGMENTI DI MEMORIA CONDIVISA --
    if(shmem_get(ftok_file_path, KEY_SHMEM_STATISTICHE, &shmem_statistiche) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile collegarsi alla memoria condivisa delle statistiche!");
        return 0;
    }

    if(shmem_get_ro(ftok_file_path, KEY_SHMEM_STAZIONI, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile collegarsi alla memoria condivisa delle stazioni!");
        return 0;
    }
    if(shmem_read(stazioni, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile leggere dalla memoria condivisa delle stazioni!");
        return 0;
    }

    if(shmem_get_ro(ftok_file_path, KEY_SHMEM_PARAMETRI_AUSILIARI, &shmem_par_aux) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile collegarsi alla memoria condivisa dei parametri ausiliari!");
        return 0;
    }
    if(shmem_read(&par_aux, &shmem_par_aux) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile leggere dalla memoria condivisa dei parametri ausiliari!");
        return 0;
    }

    if(shmem_get_ro(ftok_file_path, KEY_SHMEM_SIM_STATUS, &shmem_sim_status) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile collegarsi alla memoria condivisa dello stato della simulazione!");
        return 0;
    }

    // -- SEMAFORI --
    id_sem_stdout = sem_get(ftok_file_path, KEY_SEM_STDOUT);
    if(id_sem_stdout == -1) {
        LOG_ERROR("UTENTE", "Impossibile collegarsi al semaforo di controllo dello STDOUT!");
        return 0;
    }

    id_sem_sim_status = sem_get(ftok_file_path, KEY_SEM_SIM_STATUS);
    if(id_sem_sim_status == -1) {
        LOG_ERROR("UTENTE", "Impossibile collegarsi al semaforo di controllo del cambiamento di stato!");
        return 0;
    }

    id_sem_ctrl_utenti = sem_get(ftok_file_path, KEY_SEM_CTRL_UTENTI);
    if(id_sem_ctrl_utenti == -1) {
        LOG_ERROR("UTENTE", "Impossibile collegarsi al semaforo di controllo degli UTENTI!");
        return 0;
    }

    id_sem_ticket_utenti = sem_get(ftok_file_path, KEY_SEM_TICKET_UTENTI);
    if(id_sem_ticket_utenti == -1) {
        LOG_ERROR("UTENTE", "Impossibile collegarsi al semaforo di controllo della timbratrice!");
        return 0;
    }

    id_sem_table_seats = sem_get(ftok_file_path, KEY_SEM_TABLE_SEATS);
    if(id_sem_table_seats == -1) {
        LOG_ERROR("UTENTE", "Impossibile collegarsi al semaforo di controllo dei tavoli!");
        return 0;
    }

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        id_sem_srvc_utenti[s] = sem_get(ftok_file_path, GET_SEM_SRVC_UTENTI_KEY(s));
        if(id_sem_srvc_utenti[s] == -1) {
            LOG_ERROR("UTENTE", "Impossibile collegarsi al semaforo servizio UTENTI della stazione %s!", STAZIONE_TO_STR(s));
            return 0;
        }
    }

    // -- CODE MESSAGGI --
    id_mqueue_comunicazioni_resp = mqueue_get(ftok_file_path, KEY_MQUEUE_COMUNICAZIONI_RESP);
    if(id_mqueue_comunicazioni_resp == -1) {
        LOG_ERROR("UTENTE", "Impossibile collegarsi alla coda messaggi comunicazioni RESPONSABILE!");
        return 0;
    }

    id_mqueue_ticket_utenti = mqueue_get(ftok_file_path, KEY_MQUEUE_TICKET_UTENTI);
    if(id_mqueue_ticket_utenti == -1) {
        LOG_ERROR("UTENTE", "Impossibile collegarsi alla coda messaggi della timbratrice!");
        return 0;
    }

    id_mqueue_table_seats = mqueue_get(ftok_file_path, KEY_MQUEUE_TABLE_SEATS);
    if(id_mqueue_table_seats == -1) {
        LOG_ERROR("UTENTE", "Impossibile collegarsi alla coda messaggi dei tavoli!");
        return 0;
    }

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        id_mqueue_srvc_utenti[s] = mqueue_get(ftok_file_path, GET_MQUEUE_SRVC_UTENTI_KEY(s));
        if(id_mqueue_srvc_utenti[s] == -1) {
            LOG_ERROR("UTENTE", "Impossibile collegarsi alla coda messaggi servizio UTENTI della stazione %s!", STAZIONE_TO_STR(s));
            return 0;
        }
    }

    return 1;
}

// Libera le strutture ArrayList al momento della terminazione del processo
void free_all_resources(void) {
    for(int i = 0; i < NUM_CATEGORIE_PIATTI; i++) {
        arraylist_free(&available_dishes[i]);
    }

    arraylist_free(&staz_da_visitare);
}

// Controlla lo stato della simulazione leggendo il valore in memoria condivisa
retcode_t controlla_stato_simulazione(void) {
    int stato;

    if(shmem_read(&stato, &shmem_sim_status) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile leggere dalla memoria condivisa dello stato della simulazione!");
        return RET_GENERIC_ERR;
    }

    if(stato != SIM_STATUS_OPEN) {
        return RET_INTERR;
    }

    return RET_SUCCESS;
}

// Permette all'UTENTE di timbrare il ticket
int timbra_ticket(void) {
    UTMPRequest request;
    UTMPResponse response;

    // DEBUG: SLEEP?
    LOG_USR(id_sem_stdout, "Ho timbrato il mio ticket. Procedo oltre!");

    // Controllo se ci sono UTENTI in attesa per comunicare che ho finito di timbrare
    switch(mqueue_receive_nowait(id_mqueue_ticket_utenti, -UTMP_TYP_PROC_WAIT, &request, sizeof(request))) {
        case MQUEUE_SUCCESS:
            // Controllo se il RESPONSABILE ordina di non avvisare altri UTENTI
            if(request.type == UTMP_TYP_INT_RECV) {
                break;
            }

            // L'UTENTE comunica che ha finito di timbrare
            response = (UTMPResponse) {
                .type = request.client,
                .server = getpid(),
                .status_code = UTMP_CODE_ENDRS_TCK,
            };

            if(mqueue_send(id_mqueue_ticket_utenti, response.type, &response, sizeof(response)) != MQUEUE_SUCCESS) {
                LOG_ERROR("UTENTE", "Impossibile inviare messaggi nella coda della timbratrice!");
                return 0;
            }
            break;

        case MQUEUE_EMPTY_ERR:
            break;

        default:
            LOG_ERROR("UTENTE", "Impossibile ricevere messaggi dalla coda della timbratrice!");
            return 0;
    }

    // L'UTENTE rilascia il semaforo liberando il posto
    if(sem_release(id_sem_ticket_utenti, 0) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile rilasciare il semaforo di controllo della timbratrice!");
        return 0;
    }

    return 1;
}

// Permette all'UTENTE di mettersi in coda alla timbratrice
retcode_t validazione_biglietto(void) {
    // Controllo di sicurezza prima di recarsi alla timbratrice
    switch(controlla_stato_simulazione()) {
        case RET_SUCCESS:
            LOG_USR(id_sem_stdout, "Vado a timbrare il ticket!");
            break;
        case RET_INTERR:
            LOG_USR(id_sem_stdout, "Stavo andando a timbrare il ticket ma la mensa è stata chiusa!");
            return RET_INTERR;
        default:
            return RET_GENERIC_ERR;
    }

    // Controllo se il timbratrice è libera
    switch(sem_lock_nowait(id_sem_ticket_utenti, 0)) {
        case SEM_SUCCESS:
            return timbra_ticket() ? RET_SUCCESS : RET_GENERIC_ERR;
        case SEM_ZERO_VAL_ERR:
            break;
        default:
            LOG_ERROR("UTENTE", "Impossibile bloccare il semaforo di controllo della timbratrice!");
            return RET_GENERIC_ERR;
    }

    // La timbratrice non è libera, l'UTENTE si mette in coda
    // Costruzione della richiesta
    UTMPRequest request = {
        .type = UTMP_TYP_PROC_WAIT,
        .client = getpid(),
        .payload = 0
    };
    UTMPResponse response;

    // Controllo di sicurezza prima di operazione bloccante
    switch(controlla_stato_simulazione()) {
        case RET_SUCCESS:
            LOG_USR(id_sem_stdout, "Mi metto in coda per timbrare il ticket!");
            break;
        case RET_INTERR:
            LOG_USR(id_sem_stdout, "Stavo andando a timbrare il ticket ma la mensa è stata chiusa!");
            return RET_INTERR;
        default:
            return RET_GENERIC_ERR;
    }

    // Invio della richiesta
    if(mqueue_send(id_mqueue_ticket_utenti, request.type, &request, sizeof(request)) != MQUEUE_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile inviare messaggi nella coda della timbratrice!");
        return RET_GENERIC_ERR;
    }

    // Attesa della risposta
    if(mqueue_receive(id_mqueue_ticket_utenti, getpid(), &response, sizeof(response)) != MQUEUE_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile ricevere messaggi dalla coda della timbratrice!");
        return RET_GENERIC_ERR;
    }

    // Controllo se il RESPONSABILE congeda l'UTENTE
    if(response.status_code == UTMP_CODE_STOP_WAIT) {
        LOG_USR(id_sem_stdout, "Ero in coda alla timbratrice ma la mensa è stata chiusa!");
        return RET_INTERR;
    }

    // L'UTENTE blocca il semaforo liberando il posto
    if(sem_lock(id_sem_ticket_utenti, 0) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile bloccare il semaforo di controllo della timbratrice!");
        return 0;
    }

    return timbra_ticket() ? RET_SUCCESS : RET_GENERIC_ERR;
}

// Permette all'UTENTE di scegliere il menù o un singolo piatto
void scegli_piatti(int menu_scelto[], TipoStazione filtro) {
    char log_output[LOG_BUF_SIZE];

    // Controlla se è la prima scelta dell'UTENTE
    if(filtro == TS_NESSUNA) {
        menu_scelto[TS_PRIMI] = CODICE_PIATTO_SCELTO;
        menu_scelto[TS_SECONDI] = CODICE_PIATTO_SCELTO;

        // Codice per scegliere CAFFÈ
        if(GENERA_PROBABILITA(PROB_PRENDI_CAFFE)) {
            menu_scelto[TS_CAFFE] = CODICE_PIATTO_SCELTO;
        } else {
            menu_scelto[TS_CAFFE] = CODICE_PIATTO_NON_SCELTO;
        }

        snprintf(log_output, LOG_BUF_SIZE, "Menù scelto --> - ");
    } else {
        snprintf(log_output, LOG_BUF_SIZE, "Cambio --> - ");
    }

    for(TipoStazione s = TS_PRIMI; s <= TS_CAFFE; s++) {
        // Salto le categorie che l'utente non ha voluto prendere
        if(menu_scelto[s] == CODICE_PIATTO_NON_SCELTO) {
            continue;
        }

        // Scelta del menù intero (costruzione lista disponibilità)
        if(filtro == TS_NESSUNA) {
            for(int p = 0; p < stazioni[s].num_piatti; p++) {
                arraylist_push(available_dishes[s], p);
            }
        }

        // Scelta del menu (scelta casuale in base alle disponibilità)
        if(filtro == s || filtro == TS_NESSUNA) {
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

    LOG_USR(id_sem_stdout, "%s", log_output);
}

// Restituisce la stazione con la coda più corta
// In caso di errore restituisce TS_NESSUNA
TipoStazione scegli_coda_stazione(void) {
    // Controlla se rimane solo la CASSA da visitare
    if(arraylist_length(staz_da_visitare) == 0) {
        return TS_CASSA;
    }

    // Calcolo della coda più corta alle stazioni che deve ancora visitare
    size_t mqueue_min_count = 0;
    TipoStazione stazione_scelta = TS_NESSUNA;
    for(size_t i = 0; i < arraylist_length(staz_da_visitare); i++) {
        size_t mqueue_count = 0;
        TipoStazione stazione = arraylist_at(staz_da_visitare, i);

        // Conteggio messaggi in coda
        if(mqueue_msg_count(id_mqueue_srvc_utenti[stazione], &mqueue_count) != MQUEUE_SUCCESS) {
            LOG_ERROR("UTENTE", "Impossibile contare il numero di messaggi nella coda servizio UTENTI della stazione %s!", STAZIONE_TO_STR(stazione));
            return TS_NESSUNA;
        }

        // Salvataggio valore minimo
        if(mqueue_count < mqueue_min_count || i == 0) {
            mqueue_min_count = mqueue_count;
            stazione_scelta = stazione;
        }
    }

    // Rimuove la stazione per marcarla come visitata
    arraylist_remove(staz_da_visitare, stazione_scelta);

    return stazione_scelta;
}

// Permette all'UTENTE di mettersi in coda alla stazione ed a processare la risposta ottenuta
retcode_t effettua_ordinazione(int menu_scelto[], TipoStazione stazione, int *retry_sem_idx) {
    // Costruzione della richiesta
    SIPRequest request = {
        .type = *retry_sem_idx == -1 ? SIP_TYP_PROC_WAIT : SIP_TYP_PROC_RETR,
        .client = getpid(),
        .payload = 0 // Lasciare a 0
    };
    SIPResponse response;

    // Impostazione payload a seconda della stazione
    if(stazione == TS_CASSA) {
        if(menu_scelto[TS_PRIMI] >= CODICE_PIATTO_SCELTO) {
            request.payload = SIP_BW_CHOOSE_CAT(request.payload, SIP_BW_FIRST_CAT);
        }
        if(menu_scelto[TS_SECONDI] >= CODICE_PIATTO_SCELTO) {
            request.payload = SIP_BW_CHOOSE_CAT(request.payload, SIP_BW_SECOND_CAT);
        }
        if(menu_scelto[TS_CAFFE] >= CODICE_PIATTO_SCELTO) {
            request.payload = SIP_BW_CHOOSE_CAT(request.payload, SIP_BW_COFFEE_CAT);
        }
    } else {
        request.payload = menu_scelto[stazione];
    }

    //DEBUG clock_gettime(CLOCK_REALTIME, &request.tempo_arrivo);

    // Controllo di sicurezza prima di operazione bloccante
    switch(controlla_stato_simulazione()) {
        case RET_SUCCESS:
            if(*retry_sem_idx == -1) {
                LOG_USR(id_sem_stdout, "Mi metto in coda alla stazione %s!", STAZIONE_TO_STR(stazione));
            }
            break;
        case RET_INTERR:
            if(*retry_sem_idx != -1) {
                if(sem_release(id_sem_srvc_utenti[stazione], *retry_sem_idx) != SEM_SUCCESS) {
                    LOG_ERROR("UTENTE", "Impossibile bloccare il semaforo servizio UTENTI della stazione %s!", STAZIONE_TO_STR(stazione));
                    return RET_GENERIC_ERR;
                }
            }

            LOG_USR(id_sem_stdout, "Stavo andando alla stazione %s ma la mensa è stata chiusa!", STAZIONE_TO_STR(stazione));
            return RET_INTERR;
        default:
            return RET_GENERIC_ERR;
    }

    // Invio della richiesta
    if(mqueue_send(id_mqueue_srvc_utenti[stazione], request.type, &request, sizeof(request)) != MQUEUE_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile inviare messaggi nella coda servizio UTENTI della stazione %s!", STAZIONE_TO_STR(stazione));
        return RET_GENERIC_ERR;
    }

    if(*retry_sem_idx != -1) {
        if(sem_release(id_sem_srvc_utenti[stazione], *retry_sem_idx) != SEM_SUCCESS) {
            LOG_ERROR("UTENTE", "Impossibile bloccare il semaforo servizio UTENTI della stazione %s!", STAZIONE_TO_STR(stazione));
            return RET_GENERIC_ERR;
        }
    }

    // Attesa della risposta
    if(mqueue_receive(id_mqueue_srvc_utenti[stazione], getpid(), &response, sizeof(response)) != MQUEUE_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile ricevere messaggi dalla coda servizio UTENTI della stazione %s!", STAZIONE_TO_STR(stazione));
        return RET_GENERIC_ERR;
    }

    // Controllo se il RESPONSABILE congeda l'UTENTE
    if(response.status_code == SIP_CODE_STOP_WAIT) {
        LOG_USR(id_sem_stdout, "Ero in coda alla stazione %s ma la mensa è stata chiusa!", STAZIONE_TO_STR(stazione));
        return RET_INTERR;
    }

    // Gestione piatto non disponibile
    if(response.status_code == SIP_CODE_FINISHED) {
        LOG_USR(id_sem_stdout, "Il piatto '%s' non è disponibile, scelgo altro!", stazioni[stazione].piatti[menu_scelto[stazione]]);

        scegli_piatti(menu_scelto, stazione);

        // Controllo se tutti i piatti della categoria sono finiti
        if(menu_scelto[stazione] == CODICE_CATEGORIA_FINITA) {
            if(*retry_sem_idx != -1) {
                if(sem_release(id_sem_srvc_utenti[stazione], *retry_sem_idx) != SEM_SUCCESS) {
                    LOG_ERROR("UTENTE", "Impossibile bloccare il semaforo servizio UTENTI della stazione %s!", STAZIONE_TO_STR(stazione));
                    return RET_GENERIC_ERR;
                }
            }

            // Condizione per lasciare la mensa se non ha trovato certi piatti
            if(menu_scelto[TS_SECONDI] == CODICE_CATEGORIA_FINITA && menu_scelto[TS_PRIMI] == CODICE_CATEGORIA_FINITA) {
                LOG_USR(id_sem_stdout, "Non ho potuto prendere nessun PRIMO e nessun SECONDO, lascio la mensa!");
                return RET_GIVE_UP;
            }

            LOG_USR(id_sem_stdout, "Non ci sono più %s disponibili, rinuncio al piatto!", STAZIONE_TO_STR(stazione));

            return RET_SKIP_CATEGORY;
        }

        // Impostazione dell'indice del semaforo, usato per bloccare
        // l'OPERATORE in modo da non perdere priorità in coda
        *retry_sem_idx = response.i_sem;

        return RET_RETRY_CATEGORY;
    }

    // Piatto scelto disponibile
    // Blocco il semaforo servizio UTENTI per aspettare che l'OPERATORE consegni il piatto
    if(sem_lock(id_sem_srvc_utenti[stazione], response.i_sem) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile bloccare il semaforo servizio UTENTI della stazione %s!", STAZIONE_TO_STR(stazione));
        return RET_GENERIC_ERR;
    }

    if(stazione == TS_CASSA) {
        LOG_USR(id_sem_stdout, "Ho pagato $ %.2f!", response.price);
    } else {
        LOG_USR(id_sem_stdout, "Ho preso il piatto '%s'!", stazioni[stazione].piatti[menu_scelto[stazione]]);
    }

    return RET_SUCCESS;
}

// Simula la consumazione pasto da parte dell'UTENTE
int consuma_pasto(int menu_scelto[], int posto) {
    TNPRequest request;
    TNPResponse response;

    LOG_USR(id_sem_stdout, "Il posto %d è libero!", posto + 1);

    // Simulazione tempo consumazione pasto
    uint64_t min_consumazione = 0;

    // Costruzione tempo di attesa proporzionale ai piatti scelti
    if(menu_scelto[TS_PRIMI] >= CODICE_PIATTO_SCELTO) {
        min_consumazione += (uint64_t)genera_valore_intervallo(NUM_MIN_CONSUMAZIONE_PRIMO, PERCENT_CONSUMAZIONE_PASTO);
    }
    if(menu_scelto[TS_SECONDI] >= CODICE_PIATTO_SCELTO) {
        min_consumazione += (uint64_t)genera_valore_intervallo(NUM_MIN_CONSUMAZIONE_SECONDO, PERCENT_CONSUMAZIONE_PASTO);
    }
    if(menu_scelto[TS_CAFFE] >= CODICE_PIATTO_SCELTO) {
        min_consumazione += (uint64_t)genera_valore_intervallo(NUM_MIN_CONSUMAZIONE_CAFFE, PERCENT_CONSUMAZIONE_PASTO);
    }

    sleep_ns(min_consumazione * par_aux.n_nano_secs);

    LOG_USR(id_sem_stdout, "Ho finito di mangiare, lascio il posto %d!", posto + 1);

    // Controllo se ci sono UTENTI in attesa per comunicare il posto libero
    switch(mqueue_receive_nowait(id_mqueue_table_seats, -TNP_TYP_PROC_WAIT, &request, sizeof(request))) {
        case MQUEUE_SUCCESS:
            // Controllo se il RESPONSABILE ordina di non avvisare altri UTENTI
            if(request.type == TNP_TYP_INT_RECV) {
                break;
            }

            // L'UTENTE comunica il posto libero
            response = (TNPResponse) {
                .type = request.client,
                .server = getpid(),
                .status_code = TNP_CODE_AVAILABLE,
                .i_sem = posto
            };

            if(mqueue_send(id_mqueue_table_seats, response.type, &response, sizeof(response)) != MQUEUE_SUCCESS) {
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

    // L'UTENTE rilascia il semaforo liberando il posto
    if(sem_release(id_sem_table_seats, posto) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile rilasciare il semaforo di controllo dei tavoli!");
        return 0;
    }

    return 1;
}

// Consente all'UTENTE di cercare un posto a tavola per consumare
retcode_t trova_posto_tavolo(int menu_scelto[]) {
    TNPRequest request;
    TNPResponse response;

    // Controllo di sicurezza prima di cercare un posto libero
    switch(controlla_stato_simulazione()) {
        case RET_SUCCESS:
            LOG_USR(id_sem_stdout, "Cerco un tavolo libero!");
            break;
        case RET_INTERR:
            LOG_USR(id_sem_stdout, "Stavo andando ai tavoli ma la mensa è stata chiusa!");
            return RET_INTERR;
        default:
            return RET_GENERIC_ERR;
    }

    // Controllo se un tavolo è libero
    for(int i = 0; i < par_aux.nof_table_seats; i++) {
        switch(sem_lock_nowait(id_sem_table_seats, i)) {
            case SEM_SUCCESS:
                return consuma_pasto(menu_scelto, i) ? RET_SUCCESS : RET_GENERIC_ERR;
            case SEM_ZERO_VAL_ERR:
                break;
            default:
                LOG_ERROR("UTENTE", "Impossibile bloccare il semaforo di controllo dei tavoli");
                return RET_GENERIC_ERR;
        }
    }

    // Nessun tavolo libero, invio richiesta
    request = (TNPRequest){
        .type = TNP_TYP_PROC_WAIT,
        .client = getpid(),
        .payload = 0,
    };

    // Controllo di sicurezza prima di operazione bloccante
    switch(controlla_stato_simulazione()) {
        case RET_SUCCESS:
            LOG_USR(id_sem_stdout, "Mi metto in coda per i tavoli!");
            break;
        case RET_INTERR:
            LOG_USR(id_sem_stdout, "Stavo andando ai tavoli ma la mensa è stata chiusa!");
            return RET_INTERR;
        default:
            return RET_GENERIC_ERR;
    }

    if(mqueue_send(id_mqueue_table_seats, request.type, &request, sizeof(request)) != MQUEUE_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile inviare messaggi nella coda dei tavoli!");
        return RET_GENERIC_ERR;
    }

    // L'UTENTE attende una risposta
    if(mqueue_receive(id_mqueue_table_seats, getpid(), &response, sizeof(response)) != MQUEUE_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile ricevere messaggi dalla coda dei tavoli!");
        return RET_GENERIC_ERR;
    }

    // Controllo se il RESPONSABILE congeda l'UTENTE
    if(response.status_code == TNP_CODE_STOP_WAIT) {
        LOG_USR(id_sem_stdout, "Ero in coda per sedermi ai tavoli ma la mensa è stata chiusa!");
        return RET_INTERR;
    }

    // Tavolo disponibile blocco del semaforo
    if(sem_lock(id_sem_table_seats, response.i_sem) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile bloccare il semaforo di controllo dei tavoli!");
        return RET_GENERIC_ERR;
    }

    return consuma_pasto(menu_scelto, response.i_sem) ? RET_SUCCESS : RET_GENERIC_ERR;
}

// Inizializzazione degli ArrayList (1 volta alla creazione)
int inizializza_arraylist(void) {
    // -1 perché la CASSA deve essere visitata per ultima
    staz_da_visitare = arraylist_create(NUM_STAZIONI_DISTRIBUZIONE - 1);
    if(!staz_da_visitare) {
        LOG_ERROR("UTENTE", "Impossibile allocare l'ArrayList delle stazioni da visitare!");
        return 0;
    }

    for(TipoStazione s = TS_PRIMI; s <= TS_CAFFE; s++) {
        available_dishes[s] = arraylist_create(stazioni[s].num_piatti);
        if(!available_dishes[s]) {
            LOG_ERROR("UTENTE", "Impossibile allocare l'ArrayList delle disponibilità dei %s!", STAZIONE_TO_STR(s));
            return 0;
        }
    }

    return 1;
}

// Reset degli ArrayList (ogni volta all'apertura della mensa)
void reset_arraylist(void) {
    arraylist_clear(staz_da_visitare);

    arraylist_push(staz_da_visitare, TS_PRIMI);
    arraylist_push(staz_da_visitare, TS_SECONDI);
    arraylist_push(staz_da_visitare, TS_CAFFE);

    for(TipoStazione s = TS_PRIMI; s <= TS_CAFFE; s++) {
        arraylist_clear(available_dishes[s]);
    }
}

int esegui_task_utente(void) {
    LOG_USR(id_sem_stdout, "Entro nella mensa!");

    if(flag_ticket) {
        switch(validazione_biglietto()) {
            case RET_SUCCESS:
                break;
            case RET_INTERR:
                return 1;
            default:
                return 0;
        }
    }

    int utente_servito = 0;
    int menu_scelto[NUM_CATEGORIE_PIATTI];

    scegli_piatti(menu_scelto, TS_NESSUNA);

    int i = 0;
    int retry_sem_idx = -1;
    TipoStazione stazione = TS_PRIMI;
    while(i < NUM_STAZIONI_DISTRIBUZIONE) {
        if(retry_sem_idx == -1) {
            stazione = scegli_coda_stazione();
        }

        if(stazione == TS_NESSUNA) {
            return 0;
        }

        // L'utente ha deciso di non prendere il piatto della categoria
        if(stazione != TS_CASSA && menu_scelto[stazione] == CODICE_PIATTO_NON_SCELTO) {
            i++;
            continue;
        }

        switch(effettua_ordinazione(menu_scelto, stazione, &retry_sem_idx)) {
            case RET_SUCCESS:
                retry_sem_idx = -1;
                if(stazione == TS_CASSA) {
                    utente_servito = 1;
                }
                break;
            case RET_INTERR:
                utente_servito = 0;
                i = NUM_STAZIONI_DISTRIBUZIONE;
                break;
            case RET_RETRY_CATEGORY:
                arraylist_push(staz_da_visitare, stazione);
                i--;
                break;
            case RET_SKIP_CATEGORY:
                retry_sem_idx = -1;
                break;
            case RET_GIVE_UP:
                utente_servito = 0;
                i = NUM_STAZIONI_DISTRIBUZIONE;
                break;
            default:
                termina_processo();
        }

        i++;
    }

    if(!utente_servito) {
        return 1;
    }

    switch(trova_posto_tavolo(menu_scelto)) {
        case RET_SUCCESS:
            break;
        case RET_INTERR:
            // Rinuncia al pasto (non ha trovato posto a tavola)
            break;
        default:
            return 0;
    }

    return 1;
}

int main(int argc, char *argv[]) {
    // Impostazione callback terminazione processo
    atexit(free_all_resources);

    // Impostazione handle dei segnali
    handle_signal(SIGINT, signal_handler);
    handle_signal(SIGTERM, signal_handler);
    handle_signal(SIGTSTP, signal_handler);
    handle_signal(SIGQUIT, signal_handler);
    handle_signal(SIGHUP, signal_handler);
    handle_signal(SIGPIPE, SIG_IGN);

    // Impostazione seme numeri casuali
    srand(time(NULL) ^ getpid());

    // Controllo e parsing argomenti linea di comando
    if(argc != ARG_COUNT_UTENTE) {
        LOG_ERROR("UTENTE", "Numero di argomenti errato! SINOSSI -> %s <file_chiave> <flag_ticket> <id_gruppo>", argv[0]);
        exit(EXIT_FAILURE);
    }

    ftok_file_path = argv[1];

    if(!string_to_int(argv[2], &flag_ticket) || (flag_ticket != 0 && flag_ticket != 1)) {
        LOG_ERROR("UTENTE", "Valore di flag_ticket non valido. Deve essere un valore intero fra 0 e 1!");
        exit(EXIT_FAILURE);
    }

    // DEBUG GRUPPI

    // Caricamento risorse IPC
    if(!load_ipc_resources()) {
        exit(EXIT_FAILURE);
    }

    // Inizializzazione ArrayList
    if(!inizializza_arraylist()) {
        exit(EXIT_FAILURE);
    }

    // Avviso RESPONSABILE dell'avvenuta inizializzazione
    if(sem_lock(id_sem_ctrl_utenti, 0) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile bloccare il semaforo di controllo degli UTENTI!");
        exit(EXIT_FAILURE);
    }

    LOG_USR(id_sem_stdout, "Sono stato inizializzato correttamente!");



    int utente_processato = 0;
    int stato_simulazione = SIM_STATUS_INIT_RESPONSABILE;
    while(stato_simulazione != SIM_STATUS_END_SIM) {
        // In attesa del nuovo stato
        if(sem_lock(id_sem_sim_status, IDX_SEGNALA_UTENTI) != SEM_SUCCESS) {
            LOG_ERROR("UTENTE", "Impossibile bloccare il semaforo di controllo dello stato della simulazione!");
            termina_processo();
        }

        // Lettura valore stato memoria condivisa
        if(shmem_read(&stato_simulazione, &shmem_sim_status) != SHM_SUCCESS) {
            LOG_ERROR("UTENTE", "Impossibile leggere dalla memoria condivisa dello stato della simulazione!");
            termina_processo();
        }

        // Macchina a stati dell'UTENTE
        switch(stato_simulazione) {
            case SIM_STATUS_INIT_RESPONSABILE:
                break;

            case SIM_STATUS_START_DAY:
                reset_arraylist();
                utente_processato = 0;
                break;

            case SIM_STATUS_OPEN:
                if(utente_processato) {
                    break;
                }

                if(!esegui_task_utente()) {
                    termina_processo();
                }
                break;

            case SIM_STATUS_CLOSE:
                LOG_USR(id_sem_stdout, "Torno a casa!");
                break;

            case SIM_STATUS_END_DAY:
                break;

            default:
                break;
        }
    }

    if(sem_lock(id_sem_ctrl_utenti, 0) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile bloccare il semaforo di controllo degli UTENTI!");
        exit(EXIT_FAILURE);
    }

    LOG_USR(id_sem_stdout, "Sono stato terminato correttamente!");

    return EXIT_SUCCESS;
}
