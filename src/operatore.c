#include <utility.h>
#include <stazione_distribuzione.h>
#include <statistiche.h>

#include <ipc/shared_memory.h>
#include <ipc/semaphores.h>
#include <ipc/message_queue.h>

// --- GLOBALI ---
static char *ftok_file_path = NULL;

static Stazione stazioni[NUM_STAZIONI_DISTRIBUZIONE] = {};

static TipoStazione staz_assegn = TS_NESSUNA;
static int posto_assegn = -1;

static AuxParams par_aux = {};

static Statistiche stat = {};
static int attivo = 0;

static int count_pause = 0;

// --- RISORSE IPC ---
// Segmenti di memoria condivisa
static shmem_seg shmem_stat        = EMPTY_SHMEM_SEG;
static shmem_seg shmem_stazioni    = EMPTY_SHMEM_SEG;
static shmem_seg shmem_par_aux     = EMPTY_SHMEM_SEG;
static shmem_seg shmem_sim_status  = EMPTY_SHMEM_SEG;

// Semafori
static int id_sem_stdout                                      = -1;
static int id_sem_sim_status                                  = -1;
static int id_sem_ctrl_operatori                              = -1;
static int id_sem_count_wt_operatori                          = -1;
static int id_sem_seats_operatori[NUM_STAZIONI_DISTRIBUZIONE] = {-1, -1, -1, -1};
static int id_sem_srvc_utenti[NUM_STAZIONI_DISTRIBUZIONE]     = {-1, -1, -1, -1};

// Code di messaggi
static int id_mqueue_comm_resp                                   = -1;
static int id_mqueue_srvc_utenti[NUM_STAZIONI_DISTRIBUZIONE]     = {-1, -1, -1, -1};
static int id_mqueue_seats_operatori[NUM_STAZIONI_DISTRIBUZIONE] = {-1, -1, -1, -1};
static int id_mqueue_assign_operatori                            = -1;

// --- ENUM CODICI DI RITORNO ---
typedef enum {
    RET_SUCCESS = 0,    // Nessun errore
    RET_NO_PAUSE,       // L'operatore non va in pausa (non puo' o non vuole)
    RET_SERVING,        // L'operatore sta ancora servendo l'utente
    RET_INTERR,         // L'operatore e' in coda per lavorare e la mensa sta chiudendo
    RET_GENERIC_ERR     // Errore generico (non dovuto a stati previsti nella simulazione)
} retcode_t;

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

// Funzione wrapper handle_signal()
void signal_handler(int sig) {
    if(sig != SIGTERM) {
        termina_processo();
    }

    exit(EXIT_SUCCESS);
}

// Carica le risorse ipc utili al processo operatore
int load_ipc_resources(void) {
    // Segmenti di memoria condivisa
    if(shmem_get(ftok_file_path, KEY_SHMEM_STATISTICHE, &shmem_stat) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Errore collegamento memoria condivisa statistiche!");
        return 0;
    }

    if(shmem_get(ftok_file_path, KEY_SHMEM_STAZIONI, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Errore collegamento memoria condivisa stazioni!");
        return 0;
    }
    if(shmem_read(stazioni, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Errore lettura memoria condivisa stazioni!");
        return 0;
    }

    if(shmem_get_ro(ftok_file_path, KEY_SHMEM_PARAMETRI_AUSILIARI, &shmem_par_aux) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Errore collegamento memoria condivisa parametri ausiliari!");
        return 0;
    }
    if(shmem_read(&par_aux, &shmem_par_aux) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Errore lettura memoria condivisa parametri ausiliari!");
        return 0;
    }

    if(shmem_get_ro(ftok_file_path, KEY_SHMEM_STATO_SIMULAZIONE, &shmem_sim_status) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Errore collegamento memoria condivisa stato simulazione!");
        return 0;
    }

    // Semafori 
    id_sem_stdout = sem_get(ftok_file_path, KEY_SEM_STDOUT);
    if(id_sem_stdout == -1) {
        LOG_ERROR("OPERATORE", "Errore collegamento semaforo stdout!");
        return 0;
    }

    id_sem_sim_status = sem_get(ftok_file_path, KEY_SEM_STATO_SIMULAZIONE);
    if(id_sem_sim_status == -1) {
        LOG_ERROR("OPERATORE", "Errore collegamento semaforo stato simulazione!");
        return 0;
    }

    id_sem_ctrl_operatori = sem_get(ftok_file_path, KEY_SEM_CTRL_OPERATORI);
    if(id_sem_ctrl_operatori == -1) {
        LOG_ERROR("OPERATORE", "Errore collegamento semaforo controllo operatori!");
        return 0;
    }

    id_sem_count_wt_operatori = sem_get(ftok_file_path, KEY_SEM_COUNT_OPERATORI_ATTESA);
    if(id_sem_count_wt_operatori == -1) {
        LOG_ERROR("OPERATORE", "Errore collegamento semaforo conteggio operatori in attesa!");
        return 0;
    }

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        char key_seats;
        char key_srvc;

        switch(s) {
            case TS_PRIMI:
                key_seats = KEY_SEM_SEATS_OPERATORI_PRIMI;
                key_srvc = KEY_SEM_SRVC_UTENTI_PRIMI;
                break;
            case TS_SECONDI:
                key_seats = KEY_SEM_SEATS_OPERATORI_SECONDI;
                key_srvc = KEY_SEM_SRVC_UTENTI_SECONDI;
                break;
            case TS_CAFFE:
                key_seats = KEY_SEM_SEATS_OPERATORI_CAFFE;
                key_srvc = KEY_SEM_SRVC_UTENTI_CAFFE;
                break;
            case TS_CASSA:
                key_seats = KEY_SEM_SEATS_OPERATORI_CASSA;
                key_srvc = KEY_SEM_SRVC_UTENTI_CASSA;
                break;
            default:
                LOG_ERROR("OPERATORE", "Chiave ipc stazione %s non valida!", STAZIONE_TO_STR(s));
                return 0;
        }

        id_sem_seats_operatori[s] = sem_get(ftok_file_path, key_seats);
        if(id_sem_seats_operatori[s] == -1) {
            LOG_ERROR("OPERATORE", "Errore collegamento semaforo postazioni operatori stazione %s!", STAZIONE_TO_STR(s));
            return 0;
        }

        id_sem_srvc_utenti[s] = sem_get(ftok_file_path, key_srvc);
        if(id_sem_srvc_utenti[s] == -1) {
            LOG_ERROR("OPERATORE", "Errore collegamento semaforo servizio utenti stazione %s!", STAZIONE_TO_STR(s));
            return 0;
        }
    }

    // Code di messaggi
    id_mqueue_comm_resp = mqueue_get(ftok_file_path, KEY_MQUEUE_COMUNICAZIONI_RESP);
    if(id_mqueue_comm_resp == -1) {
        LOG_ERROR("OPERATORE", "Errore collegamento coda messaggi comunicazioni responsabile!");
        return 0;
    }

    id_mqueue_assign_operatori = mqueue_get(ftok_file_path, KEY_MQUEUE_ASSEGNAZIONE_OPERATORI);
    if(id_mqueue_assign_operatori == -1) {
        LOG_ERROR("OPERATORE", "Errore collegamento coda messaggi assegnazioni operatori!");
        return 0;
    }

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        char key_seats;
        char key_srvc;

        switch(s) {
            case TS_PRIMI:
                key_seats = KEY_MQUEUE_SEATS_OPERATORI_PRIMI;
                key_srvc = KEY_MQUEUE_SRVC_UTENTI_PRIMI;
                break;
            case TS_SECONDI:
                key_seats = KEY_MQUEUE_SEATS_OPERATORI_SECONDI;
                key_srvc = KEY_MQUEUE_SRVC_UTENTI_SECONDI;
                break;
            case TS_CAFFE:
                key_seats = KEY_MQUEUE_SEATS_OPERATORI_CAFFE;
                key_srvc = KEY_MQUEUE_SRVC_UTENTI_CAFFE;
                break;
            case TS_CASSA:
                key_seats = KEY_MQUEUE_SEATS_OPERATORI_CASSA;
                key_srvc = KEY_MQUEUE_SRVC_UTENTI_CASSA;
                break;
            default:
                LOG_ERROR("OPERATORE", "Chiave ipc stazione %s non valida!", STAZIONE_TO_STR(s));
                return 0;
        }

        id_mqueue_seats_operatori[s] = mqueue_get(ftok_file_path, key_seats);
        if(id_mqueue_seats_operatori[s] == -1) {
            LOG_ERROR("OPERATORE", "Errore collegamento coda messaggi postazioni operatori stazione %s!", STAZIONE_TO_STR(s));
            return 0;
        }

        id_mqueue_srvc_utenti[s] = mqueue_get(ftok_file_path, key_srvc);
        if(id_mqueue_srvc_utenti[s] == -1) {
            LOG_ERROR("OPERATORE", "Errore collegamento coda messaggi servizio utenti stazione %s!", STAZIONE_TO_STR(s));
            return 0;
        }
    }

    return 1;
}

// Aggiorna il campo delle statistiche specificato
int aggiorna_statistiche(CampoStat campo, void *valore) {
    // Legge e riserva la memoria delle statistiche
    if(shmem_read_lock(&stat, &shmem_stat) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Errore lettura memoria condivisa statistiche!");
        return 0;
    }

    switch(campo) {
    case STAT_NUM_PIATTI_SERVITI:
        switch(staz_assegn) {
            case TS_PRIMI:
                stat.num_piatti_serviti_day++;
                stat.num_primi_serviti_day++;
                break;
            case TS_SECONDI:
                stat.num_piatti_serviti_day++;
                stat.num_secondi_serviti_day++;
                break;
            case TS_CAFFE:
                stat.num_piatti_serviti_day++;
                stat.num_caffe_serviti_day++;
                break;
            case TS_CASSA:
                break;
            default:
                LOG_ERROR("OPERATORE", "Statistica piatti serviti stazione %s non valida!", STAZIONE_TO_STR(staz_assegn));
                return 0;
        }
        break;
    case STAT_NUM_PIATTI_AVANZATI:
        // Legge e riserva la memoria della stazioni
        if(shmem_read_lock(stazioni, &shmem_stazioni) != SHM_SUCCESS) {
            LOG_ERROR("OPERATORE", "Errore lettura memoria condivisa stazioni!");
            return 0;
        }

        switch(staz_assegn) {
            case TS_PRIMI:
                if(stat.num_primi_avanzati_day > 0) {
                    // Un operatore ha gia' contato i piatti avanzati
                    break;
                }

                for(int qt = 0; qt < stazioni[TS_PRIMI].num_piatti; qt++) {
                    stat.num_primi_avanzati_day += stazioni[TS_PRIMI].quant[qt];
                    stazioni[TS_PRIMI].quant[qt] = 0;
                }
                stat.num_piatti_avanzati_day += stat.num_primi_avanzati_day;
                break;
            case TS_SECONDI:
                if(stat.num_secondi_avanzati_day > 0) {
                    // Un operatore ha gia' contato i piatti avanzati
                    break;
                }

                for(int qt = 0; qt < stazioni[TS_SECONDI].num_piatti; qt++) {
                    stat.num_secondi_avanzati_day += stazioni[TS_SECONDI].quant[qt];
                    stazioni[TS_SECONDI].quant[qt] = 0;
                }
                stat.num_piatti_avanzati_day += stat.num_secondi_avanzati_day;
                break;
            case TS_CAFFE:
                stat.num_caffe_avanzati_day = QT_INFINITA_PIATTI; // Sono infiniti da traccia
                break;
            case TS_CASSA:
                break;
            default:
                return 0;
        }

        // Scrive e libera la memoria delle stazioni
        if(shmem_write_release(stazioni, &shmem_stazioni) != SHM_SUCCESS) {
            LOG_ERROR("OPERATORE", "Errore scrittura memoria condivisa stazioni!");
            return 0;
        }
        break;
    case STAT_NUM_OPERATORI_ATTIVI:
        // Controllo se l'operatore e' gia' stato contato come attivo
        if(attivo == 0) {
            stat.num_operatori_attivi_day++;
            attivo = 1;
        }
        break;
    case STAT_NUM_PAUSE:
        stat.num_pause_day++;
        break;
    case STAT_RICAVO:
        stat.ricavo_day += *(double *)valore;
        break;
    default:
        LOG_ERROR("OPERATORE", "Campo selezionato per aggiornare le statistiche non valido!");
        return 0;
    }

    // Scrive e libera la memoria delle statistiche
    if(shmem_write_release(&stat, &shmem_stat) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Errore scrittura memoria condivisa statistiche!");
        return 0;
    }

    return 1;
}

// Consente all'operatore di cercare una postazione di lavoro a inizio giornata
int cerca_posto_lavoro(void) {
    posto_assegn = -1;

    LOG_OPR(id_sem_stdout, "Cerco un posto disponibile alla stazione %s!", STAZIONE_TO_STR(staz_assegn));

    // Effettua una lock senza attesa su tutti i semafori delle postazioni
    for(int i = 0; i < stazioni[staz_assegn].posti_lavoro_totali && posto_assegn == -1; i++) {
        switch(sem_lock_nowait(id_sem_seats_operatori[staz_assegn], i)) {
            case SEM_SUCCESS:
                // Posto libero
                posto_assegn = i;
                break;
            case SEM_ZERO_VAL_ERR:
                // Posto occupato
                break;
            default:
                LOG_ERROR("OPERATORE", "Errore blocco semaforo postazioni operatori stazione %s!", STAZIONE_TO_STR(staz_assegn));
                return 0;
        }
    }

    if(posto_assegn != -1) {
        // L'operatore ha trovato posto di lavoro
        if(!aggiorna_statistiche(STAT_NUM_OPERATORI_ATTIVI, NULL)) {
            return 0;
        }

        LOG_OPR(id_sem_stdout, "Ho preso posizione alla stazione %s!", STAZIONE_TO_STR(staz_assegn));
    } else {
        LOG_OPR(id_sem_stdout, "Tutte le postazioni alla stazione %s sono occupate, mi metto in attesa!", STAZIONE_TO_STR(staz_assegn));
    }

    return 1;
}

// Consente all'operatore di attendere che si liberi un posto di lavoro
retcode_t attendi_turno_di_lavoro(void) {
    WNPMessage message;

    // Incrementa il semaforo del conteggio operatori in attesa
    if(sem_release(id_sem_count_wt_operatori, staz_assegn) != SEM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Errore incremento semaforo conteggio operatori in attesa!");
        return RET_GENERIC_ERR;
    }

    // Attende che una postazione di lavoro si liberi
    if(mqueue_receive(id_mqueue_seats_operatori[staz_assegn], -WNP_TYP_AVAIL, &message, sizeof(message)) != MQUEUE_SUCCESS) {
        LOG_ERROR("OPERATORE", "Errore ricezione messaggi coda postazioni operatori stazione %s!", STAZIONE_TO_STR(staz_assegn));
        return RET_GENERIC_ERR;
    }

    // Decremento semaforo conteggio operatori
    if(sem_lock(id_sem_count_wt_operatori, staz_assegn) != SEM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Errore decremento semaforo conteggio operatori in attesa!");
        return RET_GENERIC_ERR;
    }

    // Controllo se il responsabile ha congedato l'operatore
    if(message.type == WNP_TYP_INT_WAIT) {
        LOG_OPR(id_sem_stdout, "Ero in attesa che si liberasse un posto di lavoro ma la mensa e' stata chiusa!");
        return RET_INTERR;
    }

    // L'operatore occupa il posto
    if(sem_lock(id_sem_seats_operatori[staz_assegn], message.payload) != SEM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Errore blocco semaforo postazioni operatori stazione %s!", STAZIONE_TO_STR(staz_assegn));
        return RET_GENERIC_ERR;
    }
    posto_assegn = message.payload;

    // Conteggio operatore come attivo (solo una volta per operatore in giornata)
    if(!aggiorna_statistiche(STAT_NUM_OPERATORI_ATTIVI, NULL)) {
        return RET_GENERIC_ERR;
    }

    LOG_OPR(id_sem_stdout, "Si e' liberato un posto alla stazione %s!", STAZIONE_TO_STR(staz_assegn));

    return RET_SUCCESS;
}

// Permette all'operatore di processare la richiesta arrivatagli dall'utente
retcode_t process_request(void) {
    SIPRequest request;
    SIPResponse response;

    // Attesa del prossimo utente
    if(mqueue_receive(id_mqueue_srvc_utenti[staz_assegn], -SIP_TYP_PROC_WAIT, &request, sizeof(request)) != MQUEUE_SUCCESS) {
        LOG_ERROR("OPERATORE", "Errore ricezione messaggi coda servizio utenti stazione %s!", STAZIONE_TO_STR(staz_assegn));
        return RET_GENERIC_ERR;
    }

    // Controllo del tipo di richiesta ricevuto
    switch(request.type) {
        case SIP_TYP_INT_SRVC:
            // Il responsabile ha ordinato di non ricevere piu' utenti
            LOG_OPR(id_sem_stdout, "La mensa sta chiudendo, non ricevo piu' utenti alla stazione %s!", STAZIONE_TO_STR(staz_assegn));
            return RET_INTERR;
        case SIP_TYP_COMM_DISRD:
            // Non viene controllata staz_assegn per una futura generalizzazione.
            // Al momento il responsabile invia solo alla cassa il segnale.
            LOG_COMM_DIS(id_sem_stdout, "Non e' possibile effettuare i pagamenti automatici!");

            // Simulazione interruzione cassa
            sleep_ns((uint64_t)request.payload * par_aux.n_nano_secs / 60ULL);

            return RET_SUCCESS;
        case SIP_TYP_PROC_WAIT:
            // Si e' presentato un utente
            LOG_OPR(id_sem_stdout, "Si e' presentato l'utente %d alla stazione %s!", request.client, STAZIONE_TO_STR(staz_assegn));
            break;
        default:
            break;
    }

    // Processo la richiesta
    // Legge e riserva la memoria delle stazioni
    if(shmem_read_lock(stazioni, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Errore lettura memoria condivisa stazioni!");
        return RET_GENERIC_ERR;
    }

    response = (SIPResponse){
        .type = request.client,
        .server = getpid(),
        .status_code = SIP_CODE_AVAILABLE,
        .time_served = time_ns(),
        .i_sem = posto_assegn,
        .price = .0
    };

    // Costruzione payload a seconda della stazione
    if(staz_assegn == TS_CASSA) {
        // Calcolo del prezzo del pranzo
        if(SIP_BW_IS_FIELD_SET(request.payload, SIP_BW_FIRST_CAT)) {
            response.price += stazioni[staz_assegn].prezzi[TS_PRIMI];
        }
        if(SIP_BW_IS_FIELD_SET(request.payload, SIP_BW_SECOND_CAT)) {
            response.price += stazioni[staz_assegn].prezzi[TS_SECONDI];
        }
        if(SIP_BW_IS_FIELD_SET(request.payload, SIP_BW_COFFEE_CAT)) {
            response.price += stazioni[staz_assegn].prezzi[TS_CAFFE];
        }

        if(SIP_BW_IS_FIELD_SET(request.payload, SIP_BW_DISCOUNT)) {
            response.price = response.price * (100.0 - par_aux.discount_percent) / 100.0;
        }

        // Aggiornamento statistiche sul ricavo giornaliero
        if(!aggiorna_statistiche(STAT_RICAVO, &response.price)) {
            return RET_GENERIC_ERR;
        }
    } else {
        int *quant = &stazioni[staz_assegn].quant[request.payload];

        // Controllo quantita' piatto richiesto
        if(*quant == QT_INFINITA_PIATTI || *quant > 0) {
            if(*quant > 0) {
                // Decremento quantita' se non e' infinita 
                (*quant)--;
            }

            // Aggiornamento statistiche piatti serviti
            if(!aggiorna_statistiche(STAT_NUM_PIATTI_SERVITI, NULL)) {
                return RET_GENERIC_ERR;
            }
        } else {
            response.status_code = SIP_CODE_FINISHED;
        }
    }

    // Scrive e rilascia la memoria delle stazioni
    if(shmem_write_release(stazioni, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Errore scrittura memoria condivisa stazioni!");
        return RET_GENERIC_ERR;
    }

    // Invio della risposta all'utente
    if(mqueue_send(id_mqueue_srvc_utenti[staz_assegn], response.type, &response, sizeof(response)) != MQUEUE_SUCCESS) {
        LOG_ERROR("OPERATORE", "Errore invio messaggi coda servizio utenti stazione %s!", STAZIONE_TO_STR(staz_assegn));
        return RET_GENERIC_ERR;
    }

    if(response.status_code == SIP_CODE_AVAILABLE) {
        // Sleep (simulazione dell'esecuzione dell'operatore)
        uint64_t tsleep = (uint64_t)genera_valore_intervallo_percent(stazioni[staz_assegn].tempo_medio_servizio, GET_PERCENT_AVG_SRVC(staz_assegn)) * par_aux.n_nano_secs / 60ULL;
        sleep_ns(tsleep);

        // Rilascio il semaforo per liberare l'utente
        if(sem_release(id_sem_srvc_utenti[staz_assegn], posto_assegn) != SEM_SUCCESS) {
            LOG_ERROR("OPERATORE", "Errore rilascio semaforo servizio utenti stazione %s!", STAZIONE_TO_STR(staz_assegn));
            return RET_GENERIC_ERR;
        }

        LOG_OPR(id_sem_stdout, "L'utente %d ha lasciato la stazione %s!", request.client, STAZIONE_TO_STR(staz_assegn));
    } else {
        // Fermo l'operatore in modo che rimanga a processare l'utente se sceglie un altro piatto
        if(sem_lock(id_sem_srvc_utenti[staz_assegn], posto_assegn) != SEM_SUCCESS) {
            LOG_ERROR("OPERATORE", "Errore blocco semaforo servizio utenti stazione %s!", STAZIONE_TO_STR(staz_assegn));
            return RET_GENERIC_ERR;
        }

        return RET_SERVING;
    }

    return RET_SUCCESS;
}

// Consente all'operatore di controllare se e' possibile andare in pausa, e di effettuare la pausa
retcode_t decisione_pausa(void) {
    // Scelta se l'operatore vuole andare in pausa o no
    if(!GENERA_PROBABILITA(PROB_VA_IN_PAUSA)) {
        return RET_NO_PAUSE;
    }

    // Controllo numero massimo di pause
    if(count_pause >= par_aux.nof_pause) {
        LOG_OPR(id_sem_stdout, "Ho gia' fatto %d pause oggi, non posso farne altre!", count_pause);
        return RET_NO_PAUSE;
    }

    int operatori_attivi = 0;

    // Controllo se ci sono operatori in attesa
    switch(sem_lock_nowait(id_sem_count_wt_operatori, staz_assegn)) {
        case SEM_SUCCESS:
            // C'e' almeno un operatore in attesa, incremento il semaforo e invio notifica posto libero
            if(sem_release(id_sem_count_wt_operatori, staz_assegn) != SEM_SUCCESS) {
                LOG_ERROR("OPERATORE", "Errore incremento semaforo conteggio operatori in attesa!");
                return RET_GENERIC_ERR;
            }
            break;

        case SEM_ZERO_VAL_ERR:
            // Non ci sono operatori in attesa, controllo le altre postazioni
            for(int i = 0; i < stazioni[staz_assegn].posti_lavoro_totali; i++) {
                switch(sem_lock_nowait(id_sem_seats_operatori[staz_assegn], i)) {
                    case SEM_SUCCESS:
                        // Posto vuoto -> rilascia immediatamente il semaforo
                        if(sem_release(id_sem_seats_operatori[staz_assegn], i) != SEM_SUCCESS) {
                            LOG_ERROR("OPERATORE", "Errore rilascio semaforo postazioni operatori stazione %s!", STAZIONE_TO_STR(staz_assegn));
                            return RET_GENERIC_ERR;
                        }
                        break;
                    case SEM_ZERO_VAL_ERR:
                        // Non riesce a fare la lock -> la postazione e' occupata
                        operatori_attivi++;
                        break;
                    default:
                        LOG_ERROR("OPERATORE", "Errore blocco semaforo postazioni operatori stazione %s!", STAZIONE_TO_STR(staz_assegn));
                        return RET_GENERIC_ERR;
                }
            }

            // Controllo numero di operatori che stanno lavorando alla stazione
            if(operatori_attivi <= 1) {
                LOG_OPR(id_sem_stdout, "Non posso andare in pausa perche' ci sono solo io alla stazione %s!", STAZIONE_TO_STR(staz_assegn));
                return RET_NO_PAUSE;
            }
            break;

        default:
            LOG_ERROR("OPERATORE", "Errore decremento semaforo conteggio operatori in attesa!");
            return RET_GENERIC_ERR;
    }

    // Controllo stato simulazione
    int stato;
    if(shmem_read(&stato, &shmem_sim_status) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Errore lettura memoria condivisa stato simulazione!");
        return RET_GENERIC_ERR;
    }
    if(stato != SIM_STATUS_OPEN) {
        return RET_INTERR;
    }

    // Costruzione notifica posto libero
    WNPMessage message = {
        .type = WNP_TYP_AVAIL,
        .peer = getpid(),
        .payload = posto_assegn,
    };

    // Invio notifica
    if(mqueue_send(id_mqueue_seats_operatori[staz_assegn], message.type, &message, sizeof(message)) != MQUEUE_SUCCESS) {
        LOG_ERROR("OPERATORE", "Errore invio messaggi coda postazioni operatori stazione %s!", STAZIONE_TO_STR(staz_assegn));
        return RET_GENERIC_ERR;
    }

    count_pause++;

    // Aggiornamento statistiche numero pause
    if(!aggiorna_statistiche(STAT_NUM_PAUSE, NULL)) {
        return RET_GENERIC_ERR;
    }

    // L'operatore lascia il posto di lavoro
    if(sem_release(id_sem_seats_operatori[staz_assegn], posto_assegn) != SEM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Errore rilascio semaforo postazioni operatori stazione %s!", STAZIONE_TO_STR(staz_assegn));
        return RET_GENERIC_ERR;
    }
    posto_assegn = -1;
    
    LOG_OPR(id_sem_stdout, "Vado in pausa dalla stazione %s!", STAZIONE_TO_STR(staz_assegn));

    // Simulazione tempo di pausa
    uint64_t tempo_pausa = (uint64_t)genera_valore_intervallo_percent(NUM_MIN_PERIODO_PAUSA, PERCENT_PERIODO_PAUSA) * par_aux.n_nano_secs;
    sleep_ns(tempo_pausa);

    return RET_SUCCESS;
}

// Task dell'operatore appena inizia l'orario di lavoro
int esegui_task_inizio_lavoro(void) {
    // Operatore controlla a che stazione sara' assegnato
    OSPRequest request;

    if(mqueue_receive(id_mqueue_assign_operatori, OSP_TYP_ASSIGN_OPR, &request, sizeof(request)) != MQUEUE_SUCCESS) {
        LOG_ERROR("OPERATORE", "Errore ricezione messaggi coda assegnazioni operatori!");
        return 0;
    }

    // Invia notifica al responsabile sullo stato della lettura
    OSPResponse response = {
        .type = request.client,
        .server = getpid(),
        .status_code = (request.payload != TS_NESSUNA ? OSP_CODE_SUCCESS : OSP_CODE_ERROR)
    };

    if(mqueue_send(id_mqueue_assign_operatori, response.type, &response, sizeof(response)) != MQUEUE_SUCCESS) {
        LOG_ERROR("OPERATORE", "Errore invio messaggi coda assegnazioni operatori!");
        return 0;
    }

    staz_assegn = request.payload;
    LOG_OPR(id_sem_stdout, "Sono stato assegnato alla stazione %s!", STAZIONE_TO_STR(staz_assegn));

    // Cerca un posto di lavoro nella stazione assegnata
    if(!cerca_posto_lavoro()) {
        return 0;
    }

    return 1;
}

// Task dell'operatore appena apre la mensa
int esegui_task_apertura_mensa(void) {
    int stato_simulazione;

    for(;;) {
        // Lettura valore stato simulazione in memoria condivisa
        if(shmem_read(&stato_simulazione, &shmem_sim_status) != SHM_SUCCESS) {
            LOG_ERROR("OPERATORE", "Errore lettura memoria condivisa stato simulazione!");
            return 0;
        }

        // Condizione di uscita
        if(stato_simulazione != SIM_STATUS_OPEN) {
            break;
        }

        // Se l'operatore non ha trovato un posto deve attendere
        if(posto_assegn == -1) {
            switch(attendi_turno_di_lavoro()) {
                case RET_SUCCESS:
                    break;
                case RET_INTERR:
                    // Interrotto dalla chiusura della mensa
                    continue;
                default:
                    return 0;
            }
        }

        // L'operatore processa le richieste degli utenti
        switch(process_request()) {
            case RET_SUCCESS:
                break;
            case RET_SERVING:
                // Non ha finito di servire l'utente
                continue;
            case RET_INTERR:
                // Interrotto dalla chiusura della mensa
                continue;
            default:
                return 0;
        }

        // L'operatore decide se andare in pausa
        switch(decisione_pausa()) {
            case RET_SUCCESS:
                break;
            case RET_NO_PAUSE:
                // L'operatore non fa pause
                break;
            case RET_INTERR:
                // Interrotto dalla chiusura della mensa
                break;
            default:
                return 0;
        }
    }

    return 1;
}

// Task dell'operatore appena finisce la giornata di lavoro
int esegui_task_fine_lavoro(void) {
    if(posto_assegn != -1) {
        // Aggiornamento statistiche sui piatti avanzati
        if(!aggiorna_statistiche(STAT_NUM_PIATTI_AVANZATI, NULL)) {
            return 0;
        }

        // L'operatore lascia il posto se stava lavorando
        if(sem_release(id_sem_seats_operatori[staz_assegn], posto_assegn) != SEM_SUCCESS) {
            LOG_ERROR("OPERATORE", "Errore rilascio semaforo postazioni operatori stazione %s!", STAZIONE_TO_STR(staz_assegn));
            return 0;
        }
    }

    // Reset flag conteggio operatore attivo e conteggio pause giornaliere
    attivo = 0;
    count_pause = 0;

    LOG_OPR(id_sem_stdout, "Torno a casa!");

    return 1;
}

int main(int argc, char *argv[]) {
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
    if(argc != ARG_COUNT_OPERATORE) {
        LOG_ERROR("OPERATORE", "Numero di argomenti errato! SINOSSI: %s <file_chiave>", argv[0]);
        exit(EXIT_FAILURE);
    }

    ftok_file_path = argv[1];

    // Caricamento risorse ipc necessarie
    if(!load_ipc_resources()) {
        exit(EXIT_FAILURE);
    }

    // Notifica al responsabile l'avvenuta inizializzazione
    if(sem_lock(id_sem_ctrl_operatori, 0) != SEM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Errore blocco semaforo controllo operatori!");
        exit(EXIT_FAILURE);
    }

    LOG_OPR(id_sem_stdout, "Sono stato inizializzato correttamente!");



    int stato_simulazione = SIM_STATUS_INIT_RESPONSABILE;
    int stato_precedente = SIM_STATUS_INIT_RESPONSABILE;
    while(stato_simulazione != SIM_STATUS_END_SIM) {
        // In attesa del nuovo stato della simulazione
        do {
            if(sem_lock(id_sem_sim_status, IDX_SEGNALA_OPERATORI) != SEM_SUCCESS) {
                LOG_ERROR("OPERATORE", "Errore blocco semaforo stato simulazione!");
                termina_processo();
            }

            // Lettura valore stato simulazione memoria condivisa
            if(shmem_read(&stato_simulazione, &shmem_sim_status) != SHM_SUCCESS) {
                LOG_ERROR("OPERATORE", "Errore lettura memoria condivisa stato simulazione!");
                termina_processo();
            }
        } while(stato_simulazione == stato_precedente);

        stato_precedente = stato_simulazione;

        // Macchina a stati dell'operatore
        switch(stato_simulazione) {
            case SIM_STATUS_INIT_RESPONSABILE:
                break;

            case SIM_STATUS_START_DAY:
                if(!esegui_task_inizio_lavoro()) {
                    termina_processo();
                }
                break;

            case SIM_STATUS_OPEN:
                if(!esegui_task_apertura_mensa()) {
                    termina_processo();
                }
                break;

            case SIM_STATUS_CLOSE:
                break;

            case SIM_STATUS_END_DAY:
                if(!esegui_task_fine_lavoro()) {
                    termina_processo();
                }
                break;

            default:
                break;
        }
    }

    // Notifica al responsabile della corretta terminazione
    if(sem_lock(id_sem_ctrl_operatori, 0) != SEM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Errore blocco semaforo controllo operatori!");
        exit(EXIT_FAILURE);
    }

    LOG_OPR(id_sem_stdout, "Sono stato terminato correttamente!");

    return EXIT_SUCCESS;
}
