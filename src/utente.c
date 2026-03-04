#include <utility.h>
#include <stazione_distribuzione.h>
#include <statistiche.h>
#include <array_list.h>

#include <ipc/shared_memory.h>
#include <ipc/semaphores.h>
#include <ipc/message_queue.h>

// --- MACRO ---
#define CODICE_PIATTO_SCELTO      0
#define CODICE_PIATTO_NON_SCELTO -1
#define CODICE_CATEGORIA_FINITA  -2

#define NO_GROUP 0
#define IS_GROUP_LEADER(gid) ((gid) < 0)
#define GET_GROUP_SEM_IDX(x) (((x) < 0 ? -(x) : (x)) - 1)

// --- GLOBALI ---
static char *ftok_file_path = NULL;

static Stazione stazioni[NUM_STAZIONI_DISTRIBUZIONE] = {};
static ArrayList *available_dishes[NUM_CATEGORIE_PIATTI] = {NULL, NULL, NULL};
static ArrayList *staz_rimaste = NULL;

static int flag_ticket = 0;
static int id_gruppo = NO_GROUP;
static int num_utenti_gruppo_init = 0;

static AuxParams par_aux;

static Statistiche stat;

// --- RISORSE IPC ---
// Segmenti di memoria condivisa
static shmem_seg shmem_stat        = EMPTY_SHMEM_SEG;
static shmem_seg shmem_stazioni    = EMPTY_SHMEM_SEG;
static shmem_seg shmem_par_aux     = EMPTY_SHMEM_SEG;
static shmem_seg shmem_sim_status  = EMPTY_SHMEM_SEG;

// Semafori
static int id_sem_stdout                                  = -1;
static int id_sem_sim_status                              = -1;
static int id_sem_ctrl_utenti                             = -1;
static int id_sem_ticket_utenti                           = -1;
static int id_sem_tavoli                                  = -1;
static int id_sem_srvc_utenti[NUM_STAZIONI_DISTRIBUZIONE] = {-1, -1, -1, -1};
static int id_sem_mutex_groups                            = -1;
static int id_sem_wait_groups                             = -1;
static int id_sem_count_groups                            = -1;

// Code di messaggi
static int id_mqueue_comm_resp                               = -1;
static int id_mqueue_ticket_utenti                           = -1;
static int id_mqueue_tavoli                                  = -1;
static int id_mqueue_srvc_utenti[NUM_STAZIONI_DISTRIBUZIONE] = {-1, -1, -1, -1};

// --- ENUM CODICI DI RITORNO ---
typedef enum {
    RET_SUCCESS = 0,    // Nessun errore
    RET_INTERR,         // L'utente era/stava per entrare in coda e la mensa e' stata chiusa
    RET_RETRY_CATEGORY, // L'utente deve scegliere un altro piatto della stessa categoria
    RET_SKIP_CATEGORY,  // L'utente non puo' piu' scegliere piatti della categoria
    RET_GIVE_UP,        // L'utente non ha trovato piatti delle categorie primi e secondi
    RET_GENERIC_ERR     // Errore generico (non dovuto a stati previsti nella simulazione)
} retcode_t;

// --- ENUM GESTIONE GRUPPI ---
typedef enum {
    GRP_ATTENDI, GRP_LASCIA
} AzioneGruppo;

// --- FUNZIONI ---
// Comunica al responsabile la terminazione inaspettata
void termina_processo(void) {
    MCPRequest request = {
        .type = MCP_TYP_PROC_INT,
        .client = getpid(),
        .payload = 0
    };

    mqueue_send(id_mqueue_comm_resp, request.type, &request, sizeof(request));
    exit(EXIT_FAILURE);
}

// Funzione wrapper per handle_signal()
void signal_handler(int sig) {
    if(sig != SIGTERM) {
        termina_processo();
    }

    exit(EXIT_SUCCESS);
}

// Carica le risorse ipc utili al processo utente
int load_ipc_resources(void) {
    // Segmenti di memoria condivisa
    if(shmem_get(ftok_file_path, KEY_SHMEM_STATISTICHE, &shmem_stat) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Errore collegamento memoria condivisa statistiche!");
        return 0;
    }

    if(shmem_get_ro(ftok_file_path, KEY_SHMEM_STAZIONI, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Errore collegamento memoria condivisa stazioni!");
        return 0;
    }
    if(shmem_read(stazioni, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Errore lettura memoria condivisa stazioni!");
        return 0;
    }

    if(shmem_get_ro(ftok_file_path, KEY_SHMEM_PARAMETRI_AUSILIARI, &shmem_par_aux) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Errore collegamento memoria condivisa parametri ausiliari!");
        return 0;
    }
    if(shmem_read(&par_aux, &shmem_par_aux) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Errore lettura memoria condivisa parametri ausiliari!");
        return 0;
    }

    if(shmem_get_ro(ftok_file_path, KEY_SHMEM_STATO_SIMULAZIONE, &shmem_sim_status) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Errore collegamento memoria condivisa stato simulazione!");
        return 0;
    }

    // Semafori
    id_sem_stdout = sem_get(ftok_file_path, KEY_SEM_STDOUT);
    if(id_sem_stdout == -1) {
        LOG_ERROR("UTENTE", "Errore collegamento semaforo stdout!");
        return 0;
    }

    id_sem_sim_status = sem_get(ftok_file_path, KEY_SEM_STATO_SIMULAZIONE);
    if(id_sem_sim_status == -1) {
        LOG_ERROR("UTENTE", "Errore collegamento semaforo stato simulazione!");
        return 0;
    }

    id_sem_ctrl_utenti = sem_get(ftok_file_path, KEY_SEM_CTRL_UTENTI);
    if(id_sem_ctrl_utenti == -1) {
        LOG_ERROR("UTENTE", "Errore collegamento semaforo controllo utenti!");
        return 0;
    }

    id_sem_ticket_utenti = sem_get(ftok_file_path, KEY_SEM_TICKET_UTENTI);
    if(id_sem_ticket_utenti == -1) {
        LOG_ERROR("UTENTE", "Errore collegamento semaforo timbratrice!");
        return 0;
    }

    id_sem_tavoli = sem_get(ftok_file_path, KEY_SEM_TAVOLI);
    if(id_sem_tavoli == -1) {
        LOG_ERROR("UTENTE", "Errore collegamento semaforo tavoli!");
        return 0;
    }

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        char key_srvc;

        switch(s) {
            case TS_PRIMI:
                key_srvc = KEY_SEM_SRVC_UTENTI_PRIMI;
                break;
            case TS_SECONDI:
                key_srvc = KEY_SEM_SRVC_UTENTI_SECONDI;
                break;
            case TS_CAFFE:
                key_srvc = KEY_SEM_SRVC_UTENTI_CAFFE;
                break;
            case TS_CASSA:
                key_srvc = KEY_SEM_SRVC_UTENTI_CASSA;
                break;
            default:
                LOG_ERROR("UTENTE", "Chiave ipc stazione %s non valida!", STAZIONE_TO_STR(s));
                return 0;
        }

        id_sem_srvc_utenti[s] = sem_get(ftok_file_path, key_srvc);
        if(id_sem_srvc_utenti[s] == -1) {
            LOG_ERROR("UTENTE", "Errore collegamento semaforo servizio utenti stazione %s!", STAZIONE_TO_STR(s));
            return 0;
        }
    }

    id_sem_mutex_groups = sem_get(ftok_file_path, KEY_SEM_MUTEX_GRUPPI);
    if(id_sem_mutex_groups == -1) {
        LOG_ERROR("UTENTE", "Errore collegamento semaforo mutex gruppi utenti!");
        return 0;
    }

    id_sem_wait_groups = sem_get(ftok_file_path, KEY_SEM_ATTESA_GRUPPI);
    if(id_sem_wait_groups == -1) {
        LOG_ERROR("UTENTE", "Errore collegamento semaforo attesa gruppi utenti!");
        return 0;
    }

    id_sem_count_groups = sem_get(ftok_file_path, KEY_SEM_COUNT_GRUPPI);
    if(id_sem_count_groups == -1) {
        LOG_ERROR("UTENTE", "Errore collegamento semaforo conteggio gruppi utenti!");
        return 0;
    }

    if(IS_GROUP_LEADER(id_gruppo)) {
        if(sem_get_value(id_sem_count_groups, GET_GROUP_SEM_IDX(id_gruppo), &num_utenti_gruppo_init) != SEM_SUCCESS) {
            LOG_ERROR("UTENTE", "Errore lettura semaforo conteggio gruppi utenti!");
            return 0;
        }
    }

    // Code di messaggi
    id_mqueue_comm_resp = mqueue_get(ftok_file_path, KEY_MQUEUE_COMUNICAZIONI_RESP);
    if(id_mqueue_comm_resp == -1) {
        LOG_ERROR("UTENTE", "Errore collegamento coda messaggi comunicazioni responsabile!");
        return 0;
    }

    id_mqueue_ticket_utenti = mqueue_get(ftok_file_path, KEY_MQUEUE_TICKET_UTENTI);
    if(id_mqueue_ticket_utenti == -1) {
        LOG_ERROR("UTENTE", "Errore collegamento coda messaggi timbratrice!");
        return 0;
    }

    id_mqueue_tavoli = mqueue_get(ftok_file_path, KEY_MQUEUE_TAVOLI);
    if(id_mqueue_tavoli == -1) {
        LOG_ERROR("UTENTE", "Errore collegamento coda messaggi tavoli!");
        return 0;
    }

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        char key_srvc;

        switch(s) {
            case TS_PRIMI:
                key_srvc = KEY_MQUEUE_SRVC_UTENTI_PRIMI;
                break;
            case TS_SECONDI:
                key_srvc = KEY_MQUEUE_SRVC_UTENTI_SECONDI;
                break;
            case TS_CAFFE:
                key_srvc = KEY_MQUEUE_SRVC_UTENTI_CAFFE;
                break;
            case TS_CASSA:
                key_srvc = KEY_MQUEUE_SRVC_UTENTI_CASSA;
                break;
            default:
                LOG_ERROR("UTENTE", "Chiave ipc stazione %s non valida!", STAZIONE_TO_STR(s));
                return 0;
        }

        id_mqueue_srvc_utenti[s] = mqueue_get(ftok_file_path, key_srvc);
        if(id_mqueue_srvc_utenti[s] == -1) {
            LOG_ERROR("UTENTE", "Errore collegamento coda messaggi servizio utenti stazione %s!", STAZIONE_TO_STR(s));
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

    arraylist_free(&staz_rimaste);
}

// Controlla lo stato della simulazione leggendo il valore in memoria condivisa (prima di attesa sulle code)
retcode_t controlla_stato_simulazione(void) {
    int stato;

    if(shmem_read(&stato, &shmem_sim_status) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile leggere la memoria condivisa dello stato della simulazione!");
        return RET_GENERIC_ERR;
    }

    if(stato != SIM_STATUS_OPEN) {
        return RET_INTERR;
    }

    return RET_SUCCESS;
}

// Aggiorna il campo delle statistiche specificato
int aggiorna_statistiche(CampoStat campo, void *valore, TipoStazione stazione) {
    // Legge e blocca l'accesso alla memoria delle statistiche
    if(shmem_read_lock(&stat, &shmem_stat) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Errore lettura memoria condivisa statistiche!");
        return 0;
    }

    // Usata per calcolare il tempo di attesa
    double t_elapsed;
    // Usati per indirizzare i campi statistici
    double *tempo_tot = NULL, *tempo_day = NULL;
    int *campioni_tot = NULL, *campioni_day = NULL;

    // Filtraggio campo da aggiornare
    switch(campo) {
        case STAT_UTENTI_SERVITI:
            stat.num_utenti_serviti_day++;
            break;
        case STAT_UTENTI_NON_SERVITI:
            stat.num_utenti_non_serviti_day++;
            break;
        case STAT_UTENTI_RINUNCIA:
            stat.num_utenti_rinuncia_day++;
            break;
        case STAT_TEMPO_MEDIO_STAZIONI:
            // Selezione campo statistico in base alla stazione
            switch(stazione) {
                case TS_PRIMI:
                    tempo_tot = &stat.tempo_medio_primi_tot;
                    tempo_day = &stat.tempo_medio_primi_day;
                    campioni_tot = &stat.campioni_primi_tot;
                    campioni_day = &stat.campioni_primi_day;
                    break;
                case TS_SECONDI:
                    tempo_tot = &stat.tempo_medio_secondi_tot;
                    tempo_day = &stat.tempo_medio_secondi_day;
                    campioni_tot = &stat.campioni_secondi_tot;
                    campioni_day = &stat.campioni_secondi_day;
                    break;
                case TS_CAFFE:
                    tempo_tot = &stat.tempo_medio_caffe_tot;
                    tempo_day = &stat.tempo_medio_caffe_day;
                    campioni_tot = &stat.campioni_caffe_tot;
                    campioni_day = &stat.campioni_caffe_day;
                    break;
                case TS_CASSA:
                    tempo_tot = &stat.tempo_medio_cassa_tot;
                    tempo_day = &stat.tempo_medio_cassa_day;
                    campioni_tot = &stat.campioni_cassa_tot;
                    campioni_day = &stat.campioni_cassa_day;
                    break;
                default:
                    LOG_ERROR("UTENTE", "Statistico tempo medio stazione %s non valida!", STAZIONE_TO_STR(stazione));
                    return 0;
            }
            break;
        case STAT_TEMPO_MEDIO_TIMBRATRICE:
            tempo_tot = &stat.tempo_medio_timbratrice_tot;
            tempo_day = &stat.tempo_medio_timbratrice_day;
            campioni_tot = &stat.campioni_timbr_tot;
            campioni_day = &stat.campioni_timbr_day;
            break;
        case STAT_TEMPO_MEDIO_TAVOLI:
            tempo_tot = &stat.tempo_medio_tavoli_tot;
            tempo_day = &stat.tempo_medio_tavoli_day;
            campioni_tot = &stat.campioni_tavoli_tot;
            campioni_day = &stat.campioni_tavoli_day;
            break;
        default:
            LOG_ERROR("UTENTE", "Campo selezionato per aggiornare le statistiche non valido!");
            return 0;
    }

    // Aggiornamento tempi di attesa
    if(campo == STAT_TEMPO_MEDIO_STAZIONI || campo == STAT_TEMPO_MEDIO_TIMBRATRICE || campo == STAT_TEMPO_MEDIO_TAVOLI) {
        // Calcolo tempo attesa (in minuti simulati)
        t_elapsed = (double)(*(uint64_t *)valore) / par_aux.n_nano_secs;

        // Accumula sia per totali che per giornalieri
        (*tempo_tot) += t_elapsed;
        (*tempo_day) += t_elapsed;
        (*campioni_tot)++;
        (*campioni_day)++;

        stat.tempo_medio_complessivo_tot += t_elapsed;
        stat.tempo_medio_complessivo_day += t_elapsed;
        stat.campioni_compl_tot++;
        stat.campioni_compl_day++;
    }

    // Scrive i valori aggiornati e libera l'accesso alla memoria
    if(shmem_write_release(&stat, &shmem_stat) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Errore scrittura memoria condivisa statistiche!");
        return 0;
    }

    return 1;
}

// Permette all'utente di mettersi in coda alla timbratrice
retcode_t validazione_biglietto(void) {
    // Costruzione della richiesta
    SIPRequest request = {
        .type = SIP_TYP_PROC_WAIT,
        .client = getpid(),
        .time_enqueue = time_ns(),
        .payload = 0
    };
    SIPResponse response;

    // Invio della richiesta
    if(mqueue_send(id_mqueue_ticket_utenti, request.type, &request, sizeof(request)) != MQUEUE_SUCCESS) {
        LOG_ERROR("UTENTE", "Errore invio messaggi coda timbratrice!");
        return RET_GENERIC_ERR;
    }

    // Controllo di sicurezza prima di operazione bloccante
    switch(controlla_stato_simulazione()) {
        case RET_SUCCESS:
            LOG_USR(id_sem_stdout, "Mi metto in coda per timbrare il ticket!");
            break;
        case RET_INTERR:
            LOG_USR(id_sem_stdout, "Ero in coda alla timbratrice ma la mensa e' stata chiusa!");
            return RET_INTERR;
        default:
            return RET_GENERIC_ERR;
    }

    // Attesa della risposta
    if(mqueue_receive(id_mqueue_ticket_utenti, getpid(), &response, sizeof(response)) != MQUEUE_SUCCESS) {
        LOG_ERROR("UTENTE", "Errore ricezione messaggi coda timbratrice!");
        return RET_GENERIC_ERR;
    }

    // Calcolo del tempo di attesa e aggiornamento statistiche
    // Conteggio del tempo di attesa anche se il responsabile congeda l'utente
    uint64_t elapsed = response.time_served - request.time_enqueue;
    if(!aggiorna_statistiche(STAT_TEMPO_MEDIO_TIMBRATRICE, &elapsed, TS_NESSUNA)) {
        return RET_GENERIC_ERR;
    }

    // Controllo se il responsabile congeda l'utente
    if(response.status_code == SIP_CODE_STOP_WAIT) {
        LOG_USR(id_sem_stdout, "Ero in coda alla timbratrice ma la mensa e' stata chiusa!");
        return RET_INTERR;
    }

    // L'utente blocca il semaforo, attende che il biglietto venga timbrato
    if(sem_lock(id_sem_ticket_utenti, 0) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "Errore blocco semaforo timbratrice!");
        return RET_GENERIC_ERR;
    }

    LOG_USR(id_sem_stdout, "Ho timbrato il mio ticket!");

    return RET_SUCCESS;
}

// Permette all'utente di scegliere il menu' o un singolo piatto
void scegli_piatti(int menu_scelto[], TipoStazione filtro) {
    char log_output[LOG_BUF_SIZE];

    // Controlla se e' la prima scelta dell'utente
    if(filtro == TS_NESSUNA) {
        menu_scelto[TS_PRIMI] = CODICE_PIATTO_SCELTO;
        menu_scelto[TS_SECONDI] = CODICE_PIATTO_SCELTO;

        // Codice per scegliere il caffe'/dolce
        if(GENERA_PROBABILITA(PROB_PRENDI_CAFFE)) {
            menu_scelto[TS_CAFFE] = CODICE_PIATTO_SCELTO;
        } else {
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

        // Scelta del menu' intero (costruzione lista disponibilita')
        if(filtro == TS_NESSUNA) {
            for(int p = 0; p < stazioni[s].num_piatti; p++) {
                arraylist_push(available_dishes[s], p);
            }
        }

        // Scelta del menu' (scelta casuale in base alle disponibilita')
        if(filtro == s || filtro == TS_NESSUNA) {
            if(arraylist_length(available_dishes[s]) == 0) {
                menu_scelto[s] = CODICE_CATEGORIA_FINITA;
            } else {
                arraylist_random_choice(available_dishes[s], &menu_scelto[s]);
                arraylist_remove(available_dishes[s], menu_scelto[s]);
            }
        }

        // Costruzione del menu' per la stampa (esclusione piatti categoria finita)
        if(menu_scelto[s] != CODICE_CATEGORIA_FINITA) {
            strconcat(log_output, stazioni[s].piatti[menu_scelto[s]], LOG_BUF_SIZE);
            strconcat(log_output, " - ", LOG_BUF_SIZE);
        }
    }

    LOG_USR(id_sem_stdout, "%s", log_output);
}

// Restituisce la stazione con la coda piu' corta
// In caso di errore restituisce TS_NESSUNA
TipoStazione scegli_coda_stazione(void) {
    // Controlla se rimane solo la cassa da visitare
    if(arraylist_length(staz_rimaste) == 0) {
        return TS_CASSA;
    }

    // Calcolo della coda piu' corta alle stazioni che deve ancora visitare
    size_t mqueue_min_count = 0;
    TipoStazione stazione_scelta = TS_NESSUNA;
    for(size_t i = 0; i < arraylist_length(staz_rimaste); i++) {
        size_t mqueue_count = 0;
        TipoStazione stazione = arraylist_at(staz_rimaste, i);

        // Conteggio messaggi in coda
        if(mqueue_msg_count(id_mqueue_srvc_utenti[stazione], &mqueue_count) != MQUEUE_SUCCESS) {
            LOG_ERROR("UTENTE", "Errore conteggio messaggi coda servizio utenti stazione %s!", STAZIONE_TO_STR(stazione));
            return TS_NESSUNA;
        }

        // Salvataggio valore minimo
        if(mqueue_count < mqueue_min_count || i == 0) {
            mqueue_min_count = mqueue_count;
            stazione_scelta = stazione;
        }
    }

    // Rimuove la stazione per marcarla come visitata
    arraylist_remove(staz_rimaste, stazione_scelta);

    return stazione_scelta;
}

// Permette all'utente di mettersi in coda alla stazione ed a processare la risposta ottenuta
retcode_t effettua_ordinazione(int menu_scelto[], TipoStazione stazione, int *retry_sem_idx) {
    /**
     * Se retry_sem_idx != -1 significa che l'utente ha cambiato il piatto
     * e deve rimanere alla stazione, senza perdere il posto in fila.
     * In pratica l'utente ritorna in coda ma con un messaggio a
     * priorita' piu' alta in modo che l'operatore scelga lui prima di tutti gli altri,
     * facendo sembrare che l'utente sia rimasto alla stazione senza rifare la coda.
    */

    // Costruzione della richiesta (con scelta di priorita')
    SIPRequest request = {
        .type = *retry_sem_idx == -1 ? SIP_TYP_PROC_WAIT : SIP_TYP_PROC_RETR,
        .client = getpid(),
        .time_enqueue = time_ns(),
        .payload = 0 // Lasciare a 0
    };
    SIPResponse response;

    // Impostazione payload a seconda della stazione
    if(stazione == TS_CASSA) {
        if(menu_scelto[TS_PRIMI] >= CODICE_PIATTO_SCELTO) {
            request.payload = SIP_BW_SET_FIELD(request.payload, SIP_BW_FIRST_CAT);
        }
        if(menu_scelto[TS_SECONDI] >= CODICE_PIATTO_SCELTO) {
            request.payload = SIP_BW_SET_FIELD(request.payload, SIP_BW_SECOND_CAT);
        }
        if(menu_scelto[TS_CAFFE] >= CODICE_PIATTO_SCELTO) {
            request.payload = SIP_BW_SET_FIELD(request.payload, SIP_BW_COFFEE_CAT);
        }

        // Gestione sconto ticket
        if(flag_ticket) {
            request.payload = SIP_BW_SET_FIELD(request.payload, SIP_BW_DISCOUNT);
        }
    } else {
        request.payload = menu_scelto[stazione];
    }

    // Invio della richiesta
    if(mqueue_send(id_mqueue_srvc_utenti[stazione], request.type, &request, sizeof(request)) != MQUEUE_SUCCESS) {
        LOG_ERROR("UTENTE", "Errore invio messaggi coda servizio stazione %s!", STAZIONE_TO_STR(stazione));
        return RET_GENERIC_ERR;
    }

    if(*retry_sem_idx != -1) {
        // Rilascio l'operatore in modo che riceva il messaggio a priorita' piu' alta
        if(sem_release(id_sem_srvc_utenti[stazione], *retry_sem_idx) != SEM_SUCCESS) {
            LOG_ERROR("UTENTE", "Errore rilascio semaforo servizio utenti stazione %s!", STAZIONE_TO_STR(stazione));
            return RET_GENERIC_ERR;
        }
    }

    // Controllo di sicurezza prima di operazione bloccante
    switch(controlla_stato_simulazione()) {
        case RET_SUCCESS:
            if(*retry_sem_idx == -1) {
                LOG_USR(id_sem_stdout, "Mi metto in coda alla stazione %s!", STAZIONE_TO_STR(stazione));
            }
            break;
        case RET_INTERR:
            LOG_USR(id_sem_stdout, "Ero in coda alla stazione %s ma la mensa e' stata chiusa!", STAZIONE_TO_STR(stazione));
            return RET_INTERR;
        default:
            return RET_GENERIC_ERR;
    }

    // Attesa della risposta
    if(mqueue_receive(id_mqueue_srvc_utenti[stazione], getpid(), &response, sizeof(response)) != MQUEUE_SUCCESS) {
        LOG_ERROR("UTENTE", "Errore ricezione messaggi coda servizio utenti stazione %s!", STAZIONE_TO_STR(stazione));
        return RET_GENERIC_ERR;
    }

    // Calcolo del tempo di attesa e aggiornamento statistiche
    uint64_t elapsed = response.time_served - request.time_enqueue;
    if(!aggiorna_statistiche(STAT_TEMPO_MEDIO_STAZIONI, &elapsed, stazione)) {
        return RET_GENERIC_ERR;
    }

    // Controllo se il responsabile congeda l'utente
    if(response.status_code == SIP_CODE_STOP_WAIT) {
        LOG_USR(id_sem_stdout, "Ero in coda alla stazione %s ma la mensa e' stata chiusa!", STAZIONE_TO_STR(stazione));
        return RET_INTERR;
    }

    // Selezione codice di stato della risposta
    if(response.status_code == SIP_CODE_FINISHED) {
        // L'operatore ha bloccato il semaforo di servizio e attende azione dell'utente

        // Gestione caso piatto non disponibile
        LOG_USR(id_sem_stdout, "Il piatto '%s' non e' disponibile, scelgo altro!", stazioni[stazione].piatti[menu_scelto[stazione]]);

        scegli_piatti(menu_scelto, stazione);

        // Controllo se tutti i piatti della categoria sono finiti
        if(menu_scelto[stazione] == CODICE_CATEGORIA_FINITA) {
            if(*retry_sem_idx != -1) {
                // L'utente salta la categoria e libera l'operatore
                if(sem_release(id_sem_srvc_utenti[stazione], *retry_sem_idx) != SEM_SUCCESS) {
                    LOG_ERROR("UTENTE", "Errore blocco semaforo servizio utenti stazione %s!", STAZIONE_TO_STR(stazione));
                    return RET_GENERIC_ERR;
                }
            }

            // Condizione per lasciare la mensa se non ha trovato certi piatti
            if(menu_scelto[TS_SECONDI] == CODICE_CATEGORIA_FINITA && menu_scelto[TS_PRIMI] == CODICE_CATEGORIA_FINITA) {
                LOG_USR(id_sem_stdout, "Non ho potuto prendere nessun PRIMO e nessun SECONDO, lascio la mensa!");
                return RET_GIVE_UP;
            }

            LOG_USR(id_sem_stdout, "Non ci sono piu' %s disponibili, rinuncio al piatto!", STAZIONE_TO_STR(stazione));

            return RET_SKIP_CATEGORY;
        }

        // Impostazione dell'indice del semaforo, usato per bloccare
        // l'operatore in modo da non perdere priorita' in coda
        *retry_sem_idx = response.i_sem;

        return RET_RETRY_CATEGORY;
    }

    // Piatto scelto disponibile
    // Blocco il semaforo servizio utenti per aspettare che l'operatore consegni il piatto
    if(sem_lock(id_sem_srvc_utenti[stazione], response.i_sem) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "Errore blocco semaforo servizio utenti stazione %s!", STAZIONE_TO_STR(stazione));
        return RET_GENERIC_ERR;
    }

    if(stazione == TS_CASSA) {
        LOG_USR(id_sem_stdout, "Ho pagato $ %.2f!", response.price);
    } else {
        LOG_USR(id_sem_stdout, "Ho preso il piatto '%s'!", stazioni[stazione].piatti[menu_scelto[stazione]]);
    }

    return RET_SUCCESS;
}

// Consente all'utente di aspettare gli altri membri del gruppo o di lasciare il gruppo
retcode_t gestione_membri_gruppo(AzioneGruppo az) {
    LOG_USR(id_sem_stdout, "Aspetto gli altri membri del gruppo!");

    int value;

    // Blocco risorsa gestione gruppi
    if(sem_lock(id_sem_mutex_groups, GET_GROUP_SEM_IDX(id_gruppo)) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "Errore blocco semaforo mutex gruppi utenti!");
        return RET_GENERIC_ERR;
    }

    // Ottiene il valore corrente del semaforo
    if(sem_get_value(id_sem_wait_groups, GET_GROUP_SEM_IDX(id_gruppo), &value) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "Errore lettura valore semaforo attesa gruppi utenti!");
        return RET_GENERIC_ERR;
    }

    // Verifico se l'utente e' il primo ad arrivare alla barriera
    if(value == 0) {
        // Ottiene il numero dei membri del gruppo ancora attivi
        if(sem_get_value(id_sem_count_groups, GET_GROUP_SEM_IDX(id_gruppo), &value) != SEM_SUCCESS) {
            LOG_ERROR("UTENTE", "Errore lettura valore semaforo conteggio gruppi utenti!");
            return RET_GENERIC_ERR;
        }

        // Impostazione valore della barriera
        if(sem_set_value(id_sem_wait_groups, GET_GROUP_SEM_IDX(id_gruppo), value) != SEM_SUCCESS) {
            LOG_ERROR("UTENTE", "Errore impostazione semaforo attesa gruppi utenti!");
            return RET_GENERIC_ERR;
        }
    }

    // Consuma arrivo in barriera
    if(sem_lock(id_sem_wait_groups, GET_GROUP_SEM_IDX(id_gruppo)) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "Errore decremento semaforo attesa gruppi utenti!");
        return RET_GENERIC_ERR;
    }

    // Controllo se l'utente vuole lasciare il gruppo
    if(az == GRP_LASCIA) {
        // Decremento numero membri attivi del gruppo
        if(sem_lock(id_sem_count_groups, GET_GROUP_SEM_IDX(id_gruppo)) != SEM_SUCCESS) {
            LOG_ERROR("UTENTE", "Errore decremento semaforo conteggio gruppi utenti!");
            return RET_GENERIC_ERR;
        }
    }

    // Rilascio risorsa gestione gruppi
    if(sem_release(id_sem_mutex_groups, GET_GROUP_SEM_IDX(id_gruppo)) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "Errore rilascio semaforo mutex gruppi utenti!");
        return 0;
    }

    // Verifico se l'utente vuole attendere gli altri membri
    if(az == GRP_ATTENDI) {
        // Attende gli altri membri del gruppo
        if(sem_wait_zero(id_sem_wait_groups, GET_GROUP_SEM_IDX(id_gruppo), -1) != SEM_SUCCESS) {
            LOG_ERROR("UTENTE", "Errore attesa semaforo attesa gruppi utenti!");
            return RET_GENERIC_ERR;
        }

        // Controllo se nel frattempo la mensa e' stata chiusa
        switch(controlla_stato_simulazione()) {
            case RET_SUCCESS:
                break;
            case RET_INTERR:
                LOG_USR(id_sem_stdout, "Ero in attesa dei membri del mio gruppo ma la mensa e' stata chiusa!");
                return RET_INTERR;
            default:
                return RET_GENERIC_ERR;
        }
    }

    return RET_SUCCESS;
}

// Invia una richiesta al terminale dei tavoli per un numero di posti
retcode_t invia_richiesta_tavoli(const SIPRequest *request) {
    SIPResponse response;

    // Invio richiesta
    if(mqueue_send(id_mqueue_tavoli, request->type, request, sizeof(SIPRequest)) != MQUEUE_SUCCESS) {
        LOG_ERROR("UTENTE", "Errore invio messaggi coda tavoli!");
        return RET_GENERIC_ERR;
    }

    // Controllo di sicurezza prima di operazione bloccante
    switch(controlla_stato_simulazione()) {
        case RET_SUCCESS:
            LOG_USR(id_sem_stdout, "Mi metto in coda per i tavoli!");
            break;
        case RET_INTERR:
            LOG_USR(id_sem_stdout, "Ero in coda per sedermi ai tavoli ma la mensa e' stata chiusa!");
            return RET_INTERR;
        default:
            return RET_GENERIC_ERR;
    }

    // Attesa risposta
    if(mqueue_receive(id_mqueue_tavoli, getpid(), &response, sizeof(response)) != MQUEUE_SUCCESS) {
        LOG_ERROR("UTENTE", "Errore ricezione messaggi coda tavoli!");
        return RET_GENERIC_ERR;
    }

    // Calcolo del tempo di attesa e aggiornamento statistiche
    uint64_t elapsed = response.time_served - request->time_enqueue;
    if(!aggiorna_statistiche(STAT_TEMPO_MEDIO_TAVOLI, &elapsed, TS_NESSUNA)) {
        return RET_GENERIC_ERR;
    }

    // Controllo se il responsabile congeda l'utente
    if(response.status_code == SIP_CODE_STOP_WAIT) {
        LOG_USR(id_sem_stdout, "Ero in coda per sedermi ai tavoli ma la mensa e' stata chiusa!");
        return RET_INTERR;
    }

    LOG_USR(id_sem_stdout, "Si e' liberato un posto, mi siedo a tavola!");

    return RET_SUCCESS;
}

// Consente all'utente di cercare un posto a tavola per consumare
retcode_t trova_posto_tavolo(int menu_scelto[]) {
    // Costruzione della richiesta
    SIPRequest request = {
        .type = SIP_TYP_PROC_WAIT,
        .client = getpid(),
        .time_enqueue = time_ns(),
        .payload = 1
    };

    // Conteggio numero di posti da richiedere
    if(id_gruppo != NO_GROUP) {
        if(IS_GROUP_LEADER(id_gruppo)) {
            // Il leader del gruppo conta i membri e richiede un numero di posti corrispondente
            int num_posti;

            // Blocco risorsa gestione gruppi
            if(sem_lock(id_sem_mutex_groups, GET_GROUP_SEM_IDX(id_gruppo)) != SEM_SUCCESS) {
                LOG_ERROR("UTENTE", "Errore blocco semaforo mutex gruppi utenti!");
                return RET_GENERIC_ERR;
            }

            if(sem_get_value(id_sem_count_groups, GET_GROUP_SEM_IDX(id_gruppo), &num_posti) != SEM_SUCCESS) {
                LOG_ERROR("UTENTE", "Errore lettura valore semaforo conteggio gruppi utenti!");
                return RET_GENERIC_ERR;
            }

            // Blocco risorsa gestione gruppi
            if(sem_release(id_sem_mutex_groups, GET_GROUP_SEM_IDX(id_gruppo)) != SEM_SUCCESS) {
                LOG_ERROR("UTENTE", "Errore blocco semaforo mutex gruppi utenti!");
                return RET_GENERIC_ERR;
            }

            request.payload = num_posti;
            retcode_t ret_code = invia_richiesta_tavoli(&request);

            switch(ret_code) {
                case RET_SUCCESS:
                    break;
                case RET_INTERR:
                    break;
                default:
                    return RET_GENERIC_ERR;
            }

            switch(gestione_membri_gruppo(GRP_ATTENDI)) {
                case RET_SUCCESS:
                    break;
                case RET_INTERR:
                    LOG_USR(id_sem_stdout, "Stavo per sedermi al tavolo ma la mensa e' stata chiusa!");
                    return RET_INTERR;
                default:
                    return RET_GENERIC_ERR;
            }

            if(ret_code == RET_INTERR) {
                return RET_INTERR;
            }
        } else {
            // Gli altri membri del gruppo attendono che il leader riservi i tavoli
            switch(gestione_membri_gruppo(GRP_ATTENDI)) {
                case RET_SUCCESS:
                    break;
                case RET_INTERR:
                    LOG_USR(id_sem_stdout, "Stavo per sedermi al tavolo ma la mensa e' stata chiusa!");
                    return RET_INTERR;
                default:
                    return RET_GENERIC_ERR;
            }
        }
    } else {
        // Utente senza gruppo
        request.payload = 1;

        switch(invia_richiesta_tavoli(&request)) {
            case RET_SUCCESS:
                break;
            case RET_INTERR:
                LOG_USR(id_sem_stdout, "Stavo per sedermi al tavolo ma la mensa e' stata chiusa!");
                return RET_INTERR;
            default:
                return RET_GENERIC_ERR;
        }
    }

    LOG_USR(id_sem_stdout, "Si e' liberato un posto, mi siedo a tavola!");

    // Simulazione tempo consumazione pasto
    uint64_t min_consumazione = 0;

    // Costruzione tempo di attesa proporzionale ai piatti scelti
    if(menu_scelto[TS_PRIMI] >= CODICE_PIATTO_SCELTO) {
        min_consumazione += (uint64_t)genera_valore_intervallo_percent(NUM_MIN_CONSUMAZIONE_PRIMO, PERCENT_CONSUMAZIONE_PASTO);
    }
    if(menu_scelto[TS_SECONDI] >= CODICE_PIATTO_SCELTO) {
        min_consumazione += (uint64_t)genera_valore_intervallo_percent(NUM_MIN_CONSUMAZIONE_SECONDO, PERCENT_CONSUMAZIONE_PASTO);
    }
    if(menu_scelto[TS_CAFFE] >= CODICE_PIATTO_SCELTO) {
        min_consumazione += (uint64_t)genera_valore_intervallo_percent(NUM_MIN_CONSUMAZIONE_CAFFE, PERCENT_CONSUMAZIONE_PASTO);
    }

    sleep_ns(min_consumazione * par_aux.n_nano_secs);

    // l'utente lascia il posto a tavola
    if(sem_release(id_sem_tavoli, 0) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "Errore rilascio semaforo tavoli!");
        return RET_GENERIC_ERR;
    }

    LOG_USR(id_sem_stdout, "Ho finito di mangiare, lascio il posto a tavola!");

    return RET_SUCCESS;
}

// Inizializzazione degli ArrayList (1 volta alla creazione)
int inizializza_arraylist(void) {
    // -1 perche' la cassa deve essere visitata per ultima
    staz_rimaste = arraylist_create(NUM_STAZIONI_DISTRIBUZIONE - 1);
    if(!staz_rimaste) {
        LOG_ERROR("UTENTE", "Errore allocazione ArrayList stazioni da visitare!");
        return 0;
    }

    for(TipoStazione s = TS_PRIMI; s <= TS_CAFFE; s++) {
        available_dishes[s] = arraylist_create(stazioni[s].num_piatti);
        if(!available_dishes[s]) {
            LOG_ERROR("UTENTE", "Errore allocazione ArrayList disponibilita' %s!", STAZIONE_TO_STR(s));
            return 0;
        }
    }

    return 1;
}

// Reset degli ArrayList (ogni volta all'apertura della mensa)
void reset_arraylist(void) {
    arraylist_clear(staz_rimaste);

    arraylist_push(staz_rimaste, TS_PRIMI);
    arraylist_push(staz_rimaste, TS_SECONDI);
    arraylist_push(staz_rimaste, TS_CAFFE);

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
                if(id_gruppo != NO_GROUP) {
                    // Se l'utente fa parte di un gruppo avvisa gli altri membri di non aspettarlo
                    if(gestione_membri_gruppo(GRP_LASCIA) != RET_SUCCESS) {
                        return 0;
                    }
                }
                return 1;
            default:
                return 0;
        }
    }

    int utente_servito = 0;
    int menu_scelto[NUM_CATEGORIE_PIATTI];

    // Scelta menu intero
    scegli_piatti(menu_scelto, TS_NESSUNA);

    int i = 0;
    int retry_sem_idx = -1;
    TipoStazione stazione = TS_PRIMI;
    while(i < NUM_STAZIONI_DISTRIBUZIONE) {
        // Controllo se l'utente deve rimanere alla stessa stazione
        if(retry_sem_idx == -1) {
            stazione = scegli_coda_stazione();
        }

        // Gestione errori funzione scegli_coda_stazione()
        if(stazione == TS_NESSUNA) {
            return 0;
        }

        // L'utente ha deciso di non prendere il piatto della categoria
        if(stazione != TS_CASSA && menu_scelto[stazione] == CODICE_PIATTO_NON_SCELTO) {
            i++;
            continue;
        }

        // Controllo se l'utente fa parte di un gruppo
        if(id_gruppo != NO_GROUP && stazione == TS_CASSA) {
            // Gli utenti del gruppo aspettano che tutti i membri finiscano di ordinare
            switch(gestione_membri_gruppo(GRP_ATTENDI)) {
                case RET_SUCCESS:
                    break;
                case RET_INTERR:
                    // L'utente e' stato interrotto per chiusura
                    i = NUM_STAZIONI_DISTRIBUZIONE;
                    continue;
                default:
                    return 0;
            }
        }

        switch(effettua_ordinazione(menu_scelto, stazione, &retry_sem_idx)) {
            case RET_SUCCESS:
                // L'utente ha preso il piatto, deve andare alla stazione successiva
                retry_sem_idx = -1;
                if(stazione == TS_CASSA) {
                    utente_servito = 1;
                }
                break;
            case RET_INTERR:
                // L'utente e' stato interrotto per chiusura
                if(id_gruppo != NO_GROUP) {
                    // Se l'utente fa parte di un gruppo avvisa gli altri membri di non aspettarlo
                    if(gestione_membri_gruppo(GRP_LASCIA) != RET_SUCCESS) {
                        return 0;
                    }
                }

                retry_sem_idx = -1;
                i = NUM_STAZIONI_DISTRIBUZIONE;
                break;
            case RET_RETRY_CATEGORY:
                // L'utente deve scegliere un altro piatto e rimanere alla stazione
                i--;
                break;
            case RET_SKIP_CATEGORY:
                // L'utente salta la categoria e passa alla prossima stazione
                retry_sem_idx = -1;
                break;
            case RET_GIVE_UP:
                // L'utente non ha trovato nessun PRIMO e nessun SECONDO
                if(id_gruppo != NO_GROUP) {
                    // Se l'utente fa parte di un gruppo avvisa gli altri membri di non aspettarlo
                    if(gestione_membri_gruppo(GRP_LASCIA) != RET_SUCCESS) {
                        return 0;
                    }
                }

                retry_sem_idx = -1;
                i = NUM_STAZIONI_DISTRIBUZIONE;
                break;
            default:
                return 0;
        }

        i++;
    }

    // Controllo se l'utente e' stato servito e aggiorno le statistiche
    if(!utente_servito) {
        if(!aggiorna_statistiche(STAT_UTENTI_NON_SERVITI, NULL, TS_NESSUNA)) {
            return 0;
        }
        return 1;
    } else {
        if(!aggiorna_statistiche(STAT_UTENTI_SERVITI, NULL, TS_NESSUNA)) {
            return 0;
        }
    }

    switch(trova_posto_tavolo(menu_scelto)) {
        case RET_SUCCESS:
            LOG_USR(id_sem_stdout, "Torno a casa!");
            break;
        case RET_INTERR:
            // L'utente non ha trovato posti prima della chiusura e rinuncia al pasto
            if(!aggiorna_statistiche(STAT_UTENTI_RINUNCIA, NULL, TS_NESSUNA)) {
                return 0;
            }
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

    // Acquisizione e controllo argomenti linea di comando
    if(argc != ARG_COUNT_UTENTE) {
        LOG_ERROR("UTENTE", "Numero di argomenti errato! SINOSSI -> %s <file_chiave> <flag_ticket> <id_gruppo>", argv[0]);
        exit(EXIT_FAILURE);
    }

    // File chiave
    ftok_file_path = argv[1];

    // Flag ticket
    if(!string_to_int(argv[2], &flag_ticket)) {
        LOG_ERROR("UTENTE", "Valore di flag_ticket (%s) non valido!", argv[2]);
        exit(EXIT_FAILURE);
    }

    if(flag_ticket != 0 && flag_ticket != 1) {
        LOG_ERROR("UTENTE", "Il valore di flag_ticket deve essere un valore intero fra 0 e 1!");
        exit(EXIT_FAILURE);
    }

    // Id gruppo
    if(!string_to_int(argv[3], &id_gruppo)) {
        LOG_ERROR("UTENTE", "Valore di id_gruppo (%s) non valido!", argv[3]);
        exit(EXIT_FAILURE);
    }

    // Caricamento risorse IPC
    if(!load_ipc_resources()) {
        exit(EXIT_FAILURE);
    }

    // Inizializzazione ArrayList
    if(!inizializza_arraylist()) {
        exit(EXIT_FAILURE);
    }

    // Avviso responsabile dell'avvenuta inizializzazione
    if(sem_lock(id_sem_ctrl_utenti, 0) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "Errore blocco semaforo controllo utenti!");
        exit(EXIT_FAILURE);
    }

    char buf[LOG_BUF_SIZE];
    if(id_gruppo == NO_GROUP) {
        snprintf(buf, LOG_BUF_SIZE, "Sono stato inizializzato correttamente, non faccio parte di nessun gruppo!");
    } else if(IS_GROUP_LEADER(id_gruppo)) {
        snprintf(buf, LOG_BUF_SIZE, "Sono stato inizializzato correttamente, sono il leader del gruppo %d!", -id_gruppo);
    } else {
        snprintf(buf, LOG_BUF_SIZE, "Sono stato inizializzato correttamente, faccio parte del gruppo %d!", id_gruppo);
    }

    LOG_USR(id_sem_stdout, buf);



    int utente_processato = 0;
    int stato_simulazione = SIM_STATUS_INIT_RESPONSABILE;
    while(stato_simulazione != SIM_STATUS_END_SIM) {
        // In attesa del nuovo stato
        if(sem_lock(id_sem_sim_status, IDX_SEGNALA_UTENTI) != SEM_SUCCESS) {
            LOG_ERROR("UTENTE", "Errore blocco semaforo stato simulazione!");
            termina_processo();
        }

        // Lettura valore stato simulazione memoria condivisa
        if(shmem_read(&stato_simulazione, &shmem_sim_status) != SHM_SUCCESS) {
            LOG_ERROR("UTENTE", "Errore lettura memoria condivisa stato simulazione!");
            termina_processo();
        }

        // Macchina a stati dell'UTENTE
        switch(stato_simulazione) {
            case SIM_STATUS_INIT_RESPONSABILE:
                break;

            case SIM_STATUS_START_DAY:
                break;
            
            case SIM_STATUS_OPEN:
                if(utente_processato) {
                    break;
                }

                utente_processato = 1;
                reset_arraylist();

                if(!esegui_task_utente()) {
                    termina_processo();
                }
                break;

            case SIM_STATUS_CLOSE:
                break;

            case SIM_STATUS_END_DAY:
                utente_processato = 0;

                // I leader ripristinano il numero originale di membri nei gruppo
                if(IS_GROUP_LEADER(id_gruppo)) {
                    if(sem_lock(id_sem_mutex_groups, GET_GROUP_SEM_IDX(id_gruppo)) != SEM_SUCCESS) {
                        LOG_ERROR("UTENTE", "Errore blocco semaforo mutex gruppi utenti!");
                        return 0;
                    }

                    if(sem_set_value(id_sem_count_groups, GET_GROUP_SEM_IDX(id_gruppo), num_utenti_gruppo_init) != SEM_SUCCESS) {
                        LOG_ERROR("UTENTE", "Errore impostazione semaforo conteggio gruppi utenti!");
                        return 0;
                    }

                    if(sem_set_value(id_sem_wait_groups, GET_GROUP_SEM_IDX(id_gruppo), 0) != SEM_SUCCESS) {
                        LOG_ERROR("UTENTE", "Errore impostazione semaforo attesa gruppi utenti!");
                        return 0;
                    }

                    if(sem_release(id_sem_mutex_groups, GET_GROUP_SEM_IDX(id_gruppo)) != SEM_SUCCESS) {
                        LOG_ERROR("UTENTE", "Errore rilascio semaforo mutex gruppi utenti!");
                        return 0;
                    }
                }
                break;

            default:
                break;
        }
    }

    // Notifica il responsabile della corretta terminazione
    if(sem_lock(id_sem_ctrl_utenti, 0) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "Errore blocco semaforo controllo utenti!");
        exit(EXIT_FAILURE);
    }

    LOG_USR(id_sem_stdout, "Sono stato terminato correttamente!");

    return EXIT_SUCCESS;
}
