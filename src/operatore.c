#define _GNU_SOURCE

#include <utility.h>
#include <stazione_distribuzione.h>
#include <statistiche.h>

#include <ipc/shared_memory.h>
#include <ipc/semaphores.h>
#include <ipc/message_queue.h>

// --- GLOBALI ---
static char *ftok_file_path = NULL;

static Stazione stazioni[NUM_STAZIONI_DISTRIBUZIONE];

static TipoStazione stazione_assegnata = TS_NESSUNA;
static int posto_assegnato = -1;

static AuxParams par_aux;

static Statistiche stat;
static int count_pause = 0;
static int operatore_conteggiato = 0;

// --- RISORSE IPC ---
// Segmenti di memoria condivisa
shmem_seg shmem_statistiche = EMPTY_SHMEM_SEG;
shmem_seg shmem_stazioni    = EMPTY_SHMEM_SEG;
shmem_seg shmem_par_aux     = EMPTY_SHMEM_SEG;
shmem_seg shmem_sim_status  = EMPTY_SHMEM_SEG;

// Id dei semafori
int id_sem_stdout                                      = -1;
int id_sem_sim_status                                  = -1;
int id_sem_ctrl_operatori                              = -1;
int id_sem_count_opr_wait                              = -1;
int id_sem_seats_operatori[NUM_STAZIONI_DISTRIBUZIONE] = {-1, -1, -1, -1};
int id_sem_srvc_utenti[NUM_STAZIONI_DISTRIBUZIONE]     = {-1, -1, -1, -1};

// Id delle code messaggi
int id_mqueue_comunicazioni_resp                          = -1;
int id_mqueue_srvc_utenti[NUM_STAZIONI_DISTRIBUZIONE]     = {-1, -1, -1, -1};
int id_mqueue_seats_operatori[NUM_STAZIONI_DISTRIBUZIONE] = {-1, -1, -1, -1};
int id_mqueue_assegnazione_operatori                      = -1;

// --- ENUM CODICI DI RITORNO ---
typedef enum {
    RET_SUCCESS = 0,    // Nessun errore
    RET_NO_PAUSE,       // L'operatore non va in pausa (non può o non vuole)
    RET_INTERR,         // L'operatore è in coda per lavorare e la mensa sta chiudendo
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

    mqueue_send(id_mqueue_comunicazioni_resp, request.type, &request, sizeof(request));
    exit(EXIT_FAILURE);
}

// Funzione wrapper handle_signal()
void signal_handler(int sig) {
    if(sig != SIGTERM) {
        termina_processo();
    }

    exit(EXIT_SUCCESS);
}

// Carica le risorse IPC utili al processo OPERATORE
int load_ipc_resources(void) {
    if(shmem_get(ftok_file_path, KEY_SHMEM_STATISTICHE, &shmem_statistiche) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile collegarsi alla memoria condivisa delle statistiche!");
        return 0;
    }

    if(shmem_get(ftok_file_path, KEY_SHMEM_STAZIONI, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile collegarsi alla memoria condivisa delle stazioni!");
        return 0;
    }
    if(shmem_read(stazioni, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile leggere la memoria condivisa delle stazioni!");
        return 0;
    }

    if(shmem_get_ro(ftok_file_path, KEY_SHMEM_PARAMETRI_AUSILIARI, &shmem_par_aux) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile collegarsi alla memoria condivisa dei parametri ausiliari!");
        return 0;
    }
    if(shmem_read(&par_aux, &shmem_par_aux) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile leggere la memoria condivisa dei parametri ausiliari!");
        return 0;
    }

    if(shmem_get_ro(ftok_file_path, KEY_SHMEM_SIM_STATUS, &shmem_sim_status) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile collegarsi alla memoria condivisa dello stato della simulazione!");
        return 0;
    }

    id_sem_stdout = sem_get(ftok_file_path, KEY_SEM_STDOUT);
    if(id_sem_stdout == -1) {
        LOG_ERROR("OPERATORE", "Impossibile collegarsi al semaforo controllo STDOUT!");
        return 0;
    }

    id_sem_sim_status = sem_get(ftok_file_path, KEY_SEM_SIM_STATUS);
    if(id_sem_sim_status == -1) {
        LOG_ERROR("OPERATORE", "Impossibile collegarsi al semaforo controllo stato simulazione!");
        return 0;
    }

    id_sem_ctrl_operatori = sem_get(ftok_file_path, KEY_SEM_CTRL_OPERATORI);
    if(id_sem_ctrl_operatori == -1) {
        LOG_ERROR("OPERATORE", "Impossibile collegarsi al semaforo controllo OPERATORI!");
        return 0;
    }

    id_sem_count_opr_wait = sem_get(ftok_file_path, KEY_SEM_COUNT_OPR_WAIT);
    if(id_sem_count_opr_wait == -1) {
        LOG_ERROR("OPERATORE", "Impossibile collegarsi al semaforo conteggio OPERATORI in attesa!");
        return 0;
    }

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        id_sem_seats_operatori[s] = sem_get(ftok_file_path, GET_SEM_SEATS_OPERATORI_KEY(s));
        if(id_sem_seats_operatori[s] == -1) {
            LOG_ERROR("OPERATORE", "Impossibile collegarsi al semaforo controllo postazioni OPERATORI stazione %s!", STAZIONE_TO_STR(s));
            return 0;
        }

        id_sem_srvc_utenti[s] = sem_get(ftok_file_path, GET_SEM_SRVC_UTENTI_KEY(s));
        if(id_sem_srvc_utenti[s] == -1) {
            LOG_ERROR("OPERATORE", "Impossibile collegarsi al semaforo di controllo servizio UTENTI stazione %s!", STAZIONE_TO_STR(s));
            return 0;
        }
    }

    id_mqueue_comunicazioni_resp = mqueue_get(ftok_file_path, KEY_MQUEUE_COMUNICAZIONI_RESP);
    if(id_mqueue_comunicazioni_resp == -1) {
        LOG_ERROR("OPERATORE", "Impossibile collegarsi alla coda messaggi comunicazioni RESPONSABILE!");
        return 0;
    }

    id_mqueue_assegnazione_operatori = mqueue_get(ftok_file_path, KEY_MQUEUE_ASSEGNAZIONE_OPERATORI);
    if(id_mqueue_assegnazione_operatori == -1) {
        LOG_ERROR("OPERATORE", "Impossibile collegarsi alla coda messaggi assegnazioni OPERATORI!");
        return 0;
    }

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        id_mqueue_srvc_utenti[s] = mqueue_get(ftok_file_path, GET_MQUEUE_SRVC_UTENTI_KEY(s));
        if(id_mqueue_srvc_utenti[s] == -1) {
            LOG_ERROR("OPERATORE", "Impossibile collegarsi alla coda messaggi servizio UTENTI stazione %s!", STAZIONE_TO_STR(s));
            return 0;
        }

        id_mqueue_seats_operatori[s] = mqueue_get(ftok_file_path, GET_MQUEUE_SEATS_OPERATORI_KEY(s));
        if(id_mqueue_seats_operatori[s] == -1) {
            LOG_ERROR("OPERATORE", "Impossibile collegarsi alla coda messaggi postazioni OPERATORI stazione %s!", STAZIONE_TO_STR(s));
            return 0;
        }
    }

    return 1;
}

// Controlla lo stato della simulazione leggendo il valore in memoria condivisa
retcode_t controlla_stato_simulazione(void) {
    int stato;

    if(shmem_read(&stato, &shmem_sim_status) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile leggere la memoria condivisa dello stato della simulazione!");
        return RET_GENERIC_ERR;
    }

    if(stato != SIM_STATUS_OPEN) {
        return RET_INTERR;
    }

    return RET_SUCCESS;
}

// Aggiorna le statistiche
int aggiorna_statistiche(CampoStat campo, void *valore) {
    if(shmem_read_lock(&stat, &shmem_statistiche) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile leggere la memoria delle statistiche!");
        return 0;
    }

    if(campo == STAT_NUM_PIATTI_SERVITI) {
        switch(stazione_assegnata) {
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
                return 0;
        }
    } else if(campo == STAT_NUM_PIATTI_AVANZATI) {
        if(shmem_read_lock(&stazioni, &shmem_stazioni) != SHM_SUCCESS) {
            LOG_ERROR("OPERATORE", "Impossibile leggere la memoria delle stazioni!");
            return 0;
        }

        switch(stazione_assegnata) {
            case TS_PRIMI:
                if(stat.num_primi_avanzati_day > 0) {
                    break;
                }

                for(int qt = 0; qt < stazioni[TS_PRIMI].num_piatti; qt++) {
                    stat.num_primi_avanzati_day += stazioni[TS_PRIMI].quant[qt];
                }
                stat.num_piatti_avanzati_day += stat.num_primi_avanzati_day;
                break;
            case TS_SECONDI:
                if(stat.num_secondi_avanzati_day > 0) {
                    break;
                }

                for(int qt = 0; qt < stazioni[TS_SECONDI].num_piatti; qt++) {
                    stat.num_secondi_avanzati_day += stazioni[TS_SECONDI].quant[qt];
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

        if(shmem_write_release(&stazioni, &shmem_stazioni) != SHM_SUCCESS) {
            LOG_ERROR("OPERATORE", "Impossibile scrivere nella memoria delle stazioni!");
            return 0;
        }
    } else if(campo == STAT_NUM_OPERATORI_ATTIVI) {
        if(operatore_conteggiato == 0) {
            stat.num_operatori_attivi_day++;
            operatore_conteggiato = 1;
        }
    } else if(campo == STAT_NUM_PAUSE) {
        stat.num_pause_day++;
    } else if(campo == STAT_RICAVO) {
        stat.ricavo_day += *(double *)valore;
    } else {
        return 0;
    }

    if(shmem_write_release(&stat, &shmem_statistiche) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile scrivere nella memoria delle statistiche!");
        return 0;
    }

    return 1;
}

// Consente al processo OPERATORE di cercare una postazione di lavoro a inizio giornata
int cerca_posto_lavoro(void) {
    posto_assegnato = -1;

    LOG_OPR(id_sem_stdout, "Cerco un posto disponibile alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));

    for(int i = 0; i < stazioni[stazione_assegnata].posti_lavoro_totali && posto_assegnato == -1; i++) {
        switch(sem_lock_nowait(id_sem_seats_operatori[stazione_assegnata], i)) {
            case SEM_SUCCESS:
                posto_assegnato = i;
                break;
            case SEM_ZERO_VAL_ERR:
                break;
            default:
                LOG_ERROR("OPERATORE", "Impossibile bloccare il semaforo controllo postazioni OPERATORI stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
                return 0;
        }
    }

    if(posto_assegnato != -1) {
        if(!aggiorna_statistiche(STAT_NUM_OPERATORI_ATTIVI, NULL)) {
            return 0;
        }

        LOG_OPR(id_sem_stdout, "Ho preso posizione alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
    } else {
        LOG_OPR(id_sem_stdout, "Tutte le postazioni alla stazione %s sono occupate, mi metto in attesa!", STAZIONE_TO_STR(stazione_assegnata));
    }

    return 1;
}

// Consente all'OPERATORE di attendere che si liberi un posto di lavoro
retcode_t attendi_turno_di_lavoro(void) {
    WNPMessage message;

    // Controllo di sicurezza prima di operazione bloccante
    switch(controlla_stato_simulazione()) {
        case RET_SUCCESS:
            break;
        case RET_INTERR:
            LOG_OPR(id_sem_stdout, "Ero in attesa che si liberasse un posto di lavoro ma la mensa è stata chiusa!");
            return RET_INTERR;
        default:
            return RET_GENERIC_ERR;
    }

    sem_release(id_sem_count_opr_wait, stazione_assegnata);

    // Attesa postazione di lavoro libera
    if(mqueue_receive(id_mqueue_seats_operatori[stazione_assegnata], -WNP_TYP_AVAIL, &message, sizeof(message)) != MQUEUE_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile ricevere messaggi dalla coda postazioni OPERATORI stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
        return RET_GENERIC_ERR;
    }

    // Controllo se il RESPONSABILE ha congedato l'OPERATORE
    if(message.type == WNP_TYP_INT_WAIT) {
        LOG_OPR(id_sem_stdout, "Ero in attesa che si liberasse un posto di lavoro ma la mensa è stata chiusa!");
        return RET_INTERR;
    }

    sem_lock(id_sem_count_opr_wait, stazione_assegnata);

    // L'OPERATORE occupa il posto
    if(sem_lock(id_sem_seats_operatori[stazione_assegnata], message.payload) != SEM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile bloccare il semaforo controllo postazioni OPERATORI stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
        return RET_GENERIC_ERR;
    }

    posto_assegnato = message.payload;

    if(!aggiorna_statistiche(STAT_NUM_OPERATORI_ATTIVI, NULL)) {
        return RET_GENERIC_ERR;
    }

    LOG_OPR(id_sem_stdout, "Si è liberato un posto alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));

    return RET_SUCCESS;
}

// Permette all'OPERATORE di processare la richiesta arrivatagli dall'UTENTE
retcode_t process_request(void) {
    SIPRequest request;
    SIPResponse response;

    // Controllo di sicurezza prima di operazione bloccante
    switch(controlla_stato_simulazione()) {
        case RET_SUCCESS:
            break;
        case RET_INTERR:
            LOG_OPR(id_sem_stdout, "La mensa sta chiudendo, lascio la postazione alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
            return RET_INTERR;
        default:
            return RET_GENERIC_ERR;
    }

    // Attesa del prossimo UTENTE
    if(mqueue_receive(id_mqueue_srvc_utenti[stazione_assegnata], -SIP_TYP_PROC_WAIT, &request, sizeof(request)) != MQUEUE_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile ricevere messaggi dalla coda servizio UTENTI stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
        return RET_GENERIC_ERR;
    }

    // Controllo del tipo di richiesta ricevuto
    switch(request.type) {
        case SIP_TYP_INT_SRVC:
            // Il RESPONSABILE ha ordinato di non ricevere più UTENTI
            LOG_OPR(id_sem_stdout, "La mensa sta chiudendo, lascio la postazione alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
            return RET_INTERR;
        case SIP_TYP_COMM_DISRD:
            // Non viene controllata stazione_assegnata per una futura generalizzazione.
            // Al momento il responsabile invia solo alla CASSA il segnale.
            LOG_COMM_DIS(id_sem_stdout, "Non è possibile effettuare i pagamenti automatici!");

            // Simulazione interruzione cassa
            sleep_ns((uint64_t)request.payload * par_aux.n_nano_secs / 60ULL);

            return RET_SUCCESS;
        case SIP_TYP_PROC_WAIT:
            // Si è presentato un UTENTE
            if(stazione_assegnata == TS_CASSA) {
                LOG_OPR(id_sem_stdout, "Si è presentato l'utente %d alla %s!", request.client, STAZIONE_TO_STR(stazione_assegnata));
            } else {
                LOG_OPR(id_sem_stdout, 
                    "Si è presentato l'utente %d alla stazione %s, il quale ha ordinato '%s'!",
                    request.client,
                    STAZIONE_TO_STR(stazione_assegnata),
                    stazioni[stazione_assegnata].piatti[request.payload]
                );
            }
            break;
        default:
            break;
    }

    // Processo la richiesta
    if(shmem_read_lock(stazioni, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile leggere la memoria condivisa delle stazioni!");
        return RET_GENERIC_ERR;
    }

    response = (SIPResponse){
        .type = request.client,
        .server = getpid(),
        .status_code = SIP_CODE_AVAILABLE,
        .time_served = time_ns(),
        .i_sem = posto_assegnato,
        .price = .0
    };

    // Costruzione payload a seconda della stazione
    if(stazione_assegnata == TS_CASSA) {
        if(SIP_BW_IS_CHOSEN_CAT(request.payload, SIP_BW_FIRST_CAT)) {
            response.price += stazioni[stazione_assegnata].prezzi[TS_PRIMI];
        }
        if(SIP_BW_IS_CHOSEN_CAT(request.payload, SIP_BW_SECOND_CAT)) {
            response.price += stazioni[stazione_assegnata].prezzi[TS_SECONDI];
        }
        if(SIP_BW_IS_CHOSEN_CAT(request.payload, SIP_BW_COFFEE_CAT)) {
            response.price += stazioni[stazione_assegnata].prezzi[TS_CAFFE];
        }

        // Aggiornamento statistiche
        if(!aggiorna_statistiche(STAT_RICAVO, &response.price)) {
            return RET_GENERIC_ERR;
        }
    } else {
        int *quant = &stazioni[stazione_assegnata].quant[request.payload];

        if(*quant == QT_INFINITA_PIATTI || *quant > 0) {
            if(*quant > 0) {
                (*quant)--;
            }

            // Aggiornamento statistiche
            if(!aggiorna_statistiche(STAT_NUM_PIATTI_SERVITI, NULL)) {
                return RET_GENERIC_ERR;
            }
        } else {
            response.status_code = SIP_CODE_FINISHED;
        }
    }

    if(shmem_write_release(stazioni, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile scrivere nella memoria condivisa delle stazioni!");
        return RET_GENERIC_ERR;
    }

    // Invio della risposta
    if(mqueue_send(id_mqueue_srvc_utenti[stazione_assegnata], response.type, &response, sizeof(response)) != MQUEUE_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile inviare messaggi nella coda servizio UTENTI stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
        return RET_GENERIC_ERR;
    }

    if(response.status_code == SIP_CODE_AVAILABLE) {
        // Sleep (simulazione dell'esecuzione dell'OPERATORE)
        uint64_t tsleep = (uint64_t)genera_valore_intervallo_percent(stazioni[stazione_assegnata].tempo_medio_servizio, GET_PERCENT_AVG_SRVC(stazione_assegnata)) * par_aux.n_nano_secs / 60ULL;
        sleep_ns(tsleep);

        // Rilascio il semaforo per liberare l'UTENTE
        if(sem_release(id_sem_srvc_utenti[stazione_assegnata], posto_assegnato) != SEM_SUCCESS) {
            LOG_ERROR("OPERATORE", "Impossibile rilasciare il semaforo controllo servizio UTENTI stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
            return RET_GENERIC_ERR;
        }

        LOG_OPR(id_sem_stdout, "L'utente %d ha lasciato la stazione %s!", request.client, STAZIONE_TO_STR(stazione_assegnata));
    } else {
        // Fermo l'OPERATORE in modo che rimanga a processare l'UTENTE se ha scelto un altro piatto
        if(sem_lock(id_sem_srvc_utenti[stazione_assegnata], posto_assegnato)) {
            LOG_ERROR("OPERATORE", "Impossibile bloccare il semaforo controllo servizio UTENTI stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
            return RET_GENERIC_ERR;
        }
    }

    return RET_SUCCESS;
}

// Consente all'OPERATORE di controllare se è possibile andare in pausa, e di effettuare la pausa
retcode_t decisione_pausa(void) {
    // Scelta se l'OPERATORE vuole andare in pausa o no
    if(!GENERA_PROBABILITA(PROB_VA_IN_PAUSA)) {
        return RET_NO_PAUSE;
    }

    // Controllo stato simulazione
    switch(controlla_stato_simulazione()) {
        case RET_SUCCESS:
            break;
        case RET_INTERR:
            return RET_NO_PAUSE;
        default:
            return RET_GENERIC_ERR;
    }

    // Controllo numero massimo di pause
    if(count_pause >= par_aux.nof_pause) {
        LOG_OPR(id_sem_stdout, "Ho già fatto %d pause oggi, non ne posso fare altre!", count_pause);
        return RET_NO_PAUSE;
    }

    // Controllo se ci sono OPERATORI in attesa
    switch(sem_lock_nowait(id_sem_count_opr_wait, stazione_assegnata)) {
        case SEM_SUCCESS:
            // C'è almeno un operatore in attesa, non eseguo nulla e invio notifica posto libero
            break;

        case SEM_ZERO_VAL_ERR:
            // Non ci sono operatori in attesa, controllo le altre postazioni
            int operatori_attivi = 0;

            for(int i = 0; i < stazioni[stazione_assegnata].posti_lavoro_totali; i++) {
                switch(sem_lock_nowait(id_sem_seats_operatori[stazione_assegnata], i)) {
                    case SEM_SUCCESS:
                        // Posto vuoto -> Rilascia immediatamente il semaforo
                        if(sem_release(id_sem_seats_operatori[stazione_assegnata], i) != SEM_SUCCESS) {
                            LOG_ERROR("OPERATORE", "Impossibile rilasciare il semaforo controllo postazioni OPERATORI stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
                            return RET_GENERIC_ERR;
                        }
                        break;
                    case SEM_ZERO_VAL_ERR:
                        // Non riesce a fare la lock -> la postazione è occupata
                        operatori_attivi++;
                        break;
                    default:
                        LOG_ERROR("OPERATORE", "Impossibile bloccare il semaforo controllo postazioni OPERATORI stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
                        return RET_GENERIC_ERR;
                }
            }

            // Controllo numero di OPERATORI che stanno lavorando alla stazione
            if(operatori_attivi <= 1) {
                LOG_OPR(id_sem_stdout, "Non posso andare in pausa perché ci sono solo io alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
                return RET_NO_PAUSE;
            }
            break;

        default:
            return RET_GENERIC_ERR;
    }

    // Costruzione notifica posto libero
    WNPMessage message = {
        .type = WNP_TYP_AVAIL,
        .peer = getpid(),
        .payload = posto_assegnato,
    };

    // Invio notifica
    if(mqueue_send(id_mqueue_seats_operatori[stazione_assegnata], message.type, &message, sizeof(message)) != MQUEUE_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile inviare messaggi nella coda postazioni OPERATORI stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
        return RET_GENERIC_ERR;
    }

    count_pause++;

    if(!aggiorna_statistiche(STAT_NUM_PAUSE, NULL)) {
        return RET_GENERIC_ERR;
    }

    LOG_OPR(id_sem_stdout, "Vado in pausa dalla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));

    // L'OPERATORE lascia il posto di lavoro
    if(sem_release(id_sem_seats_operatori[stazione_assegnata], posto_assegnato) != SEM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile rilasciare il semaforo controllo postazioni OPERATORI stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
        return RET_GENERIC_ERR;
    }

    posto_assegnato = -1;

    // Simulazione tempo di pausa
    uint64_t tempo_pausa = (uint64_t)genera_valore_intervallo_percent(NUM_MIN_PERIODO_PAUSA, PERCENT_PERIODO_PAUSA) * par_aux.n_nano_secs;
    sleep_ns(tempo_pausa);

    return RET_SUCCESS;
}

int esegui_start_day_task(void) {
    // OPERATORE controlla a che stazione sarà assegnato
    OSPRequest request;

    if(mqueue_receive(id_mqueue_assegnazione_operatori, OSP_TYP_ASSIGN_OPR, &request, sizeof(request)) != MQUEUE_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile ricevere messaggi dalla coda assegnazioni OPERATORI!");
        return 0;
    }

    // Invia notifica al RESPONSABILE sullo stato della lettura
    OSPResponse response = {
        .type = request.client,
        .server = getpid(),
        .status_code = request.payload != TS_NESSUNA ? OSP_CODE_SUCCESS : OSP_CODE_ERROR
    };

    if(mqueue_send(id_mqueue_assegnazione_operatori, response.type, &response, sizeof(response)) != MQUEUE_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile inviare messaggi nella coda assegnazioni OPERATORI!");
        return 0;
    }

    stazione_assegnata = request.payload;
    LOG_OPR(id_sem_stdout, "Sono stato assegnato alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));

    if(!cerca_posto_lavoro()) {
        return 0;
    }

    return 1;
}

int esegui_open_task(void) {
    int stato_simulazione;

    for(;;) {
        // Lettura valore stato in memoria condivisa
        if(shmem_read(&stato_simulazione, &shmem_sim_status) != SHM_SUCCESS) {
            LOG_ERROR("OPERATORE", "Impossibile leggere dalla memoria condivisa dello stato della simulazione!");
            return 0;
        }

        // Condizione di uscita
        if(stato_simulazione != SIM_STATUS_OPEN) {
            break;
        }

        // Se l'OPERATORE non ha trovato un posto deve attendere
        if(posto_assegnato == -1) {
            switch(attendi_turno_di_lavoro()) {
                case RET_SUCCESS:
                    break;
                case RET_INTERR:
                    continue;
                default:
                    return 0;
            }
        }

        // L'OPERATORE processa le richieste degli UTENTI
        switch(process_request()) {
            case RET_SUCCESS:
                break;
            case RET_INTERR:
                continue;
            default:
                return 0;
        }

        // L'OPERATORE decide se andare in pausa
        switch(decisione_pausa()) {
            case RET_SUCCESS:
                break;
            case RET_NO_PAUSE:
                break;
            default:
                return 0;
        }
    }

    return 1;
}

int esegui_end_day_task(void) {
    // L'OPERATORE lascia il posto se stava lavorando
    if(posto_assegnato != -1) {
        if(sem_release(id_sem_seats_operatori[stazione_assegnata], posto_assegnato) != SEM_SUCCESS) {
            LOG_ERROR("OPERATORE", "Impossibile rilasciare il semaforo controllo postazioni OPERATORE stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
            return 0;
        }
    }

    if(!aggiorna_statistiche(STAT_NUM_PIATTI_AVANZATI, NULL)) {
        return 0;
    }

    operatore_conteggiato = 0;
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

    // Caricamento risorse IPC necessarie
    if(!load_ipc_resources()) {
        termina_processo();
    }

    // Notifica al RESPONSABILE l'avvenuta inizializzazione
    if(sem_lock(id_sem_ctrl_operatori, 0) != SEM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile decrementare il semaforo controllo OPERATORI!");
        exit(EXIT_FAILURE);
    }

    LOG_OPR(id_sem_stdout, "Sono stato inizializzato correttamente!");



    int stato_simulazione = SIM_STATUS_INIT_RESPONSABILE;
    while(stato_simulazione != SIM_STATUS_END_SIM) {
        // In attesa del nuovo stato
        if(sem_lock(id_sem_sim_status, IDX_SEGNALA_OPERATORI) != SEM_SUCCESS) {
            LOG_ERROR("OPERATORE", "Impossibile bloccare il semaforo controllo stato simulazione!");
            termina_processo();
        }

        // Lettura valore stato memoria condivisa
        if(shmem_read(&stato_simulazione, &shmem_sim_status) != SHM_SUCCESS) {
            LOG_ERROR("OPERATORE", "Impossibile leggere la memoria condivisa dello stato della simulazione!");
            termina_processo();
        }

        // Macchina a stati dell'OPERATORE
        switch(stato_simulazione) {
            case SIM_STATUS_INIT_RESPONSABILE:
                break;

            case SIM_STATUS_START_DAY:
                if(!esegui_start_day_task()) {
                    termina_processo();
                }
                break;

            case SIM_STATUS_OPEN:
                if(!esegui_open_task()) {
                    termina_processo();
                }
                break;

            case SIM_STATUS_CLOSE:
                break;

            case SIM_STATUS_END_DAY:
                if(!esegui_end_day_task()) {
                    termina_processo();
                }
                break;

            default:
                break;
        }
    }

    // Notifica al RESPONSABILE della corretta terminazione
    if(sem_lock(id_sem_ctrl_operatori, 0) != SEM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile decrementare il semaforo controllo OPERATORI!");
        exit(EXIT_FAILURE);
    }

    LOG_OPR(id_sem_stdout, "Sono stato terminato correttamente!");

    return EXIT_SUCCESS;
}
