#define _GNU_SOURCE

#include <utility.h>
#include <stazione_distribuzione.h>

#include <ipc/shared_memory.h>
#include <ipc/semaphores.h>
#include <ipc/message_queue.h>

// --- GLOBALI ---
char *ftok_file_path = NULL;

Stazione stazioni[NUM_STAZIONI_DISTRIBUZIONE];

int indice_assegnazione = -1;
TipoStazione stazione_assegnata = TS_NESSUNA;
int posto_assegnato = -1;

int count_pause = 0;

AuxParams par_aux;

Statistiche stat;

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

    mqueue_send(id_mqueue_comunicazioni_resp, request.type, &request, sizeof(MCPRequest));
    exit(EXIT_FAILURE);
}

// Funzione wrapper handle_signal()
void signal_handler(int sig) {
    if(sig != SIGTERM) {
        termina_processo();
    }

    exit(EXIT_SUCCESS);
}

// Controlla lo stato della simulazione leggendo il valore in memoria condivisa
int controlla_stato_simulazione(int *stato_simulazione) {
    if(shmem_read(stato_simulazione, &shmem_sim_status) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile leggere dalla memoria condivisa dello stato della simulazione!");
        return 0;
    }

    return 1;
}

// Carica le risorse IPC utili al processo OPERATORE
int load_ipc_resources(void) {
    shmem_get(ftok_file_path, KEY_SHMEM_STATISTICHE, &shmem_statistiche);

    shmem_get(ftok_file_path, KEY_SHMEM_STAZIONI, &shmem_stazioni);
    shmem_read(stazioni, &shmem_stazioni);

    shmem_get_ro(ftok_file_path, KEY_SHMEM_PARAMETRI_AUSILIARI, &shmem_par_aux);
    shmem_read(&par_aux, &shmem_par_aux);

    shmem_get_ro(ftok_file_path, KEY_SHMEM_SIM_STATUS, &shmem_sim_status);

    id_sem_stdout = sem_get(ftok_file_path, KEY_SEM_STDOUT);
    id_sem_sim_status = sem_get(ftok_file_path, KEY_SEM_SIM_STATUS);
    id_sem_ctrl_operatori = sem_get(ftok_file_path, KEY_SEM_CTRL_OPERATORI);

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        id_sem_seats_operatori[s] = sem_get(ftok_file_path, GET_SEM_SEATS_OPERATORI_KEY(s));
        id_sem_srvc_utenti[s] = sem_get(ftok_file_path, GET_SEM_SRVC_UTENTI_KEY(s));
    }

    id_mqueue_comunicazioni_resp = mqueue_get(ftok_file_path, KEY_MQUEUE_COMUNICAZIONI_RESP);
    id_mqueue_assegnazione_operatori = mqueue_get(ftok_file_path, KEY_MQUEUE_ASSEGNAZIONE_OPERATORI);

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        id_mqueue_srvc_utenti[s] = mqueue_get(ftok_file_path, GET_MQUEUE_SRVC_UTENTI_KEY(s));
        id_mqueue_seats_operatori[s] = mqueue_get(ftok_file_path, GET_MQUEUE_SEATS_OPERATORI_KEY(s));
    }

    return 1;
}

int cerca_posto_lavoro(void) {
    posto_assegnato = -1;

    LOG_OPR(id_sem_stdout, "Cerco un posto disponibile nella stazione %s!", STAZIONE_TO_STR(stazione_assegnata));

    for(int i = 0; i < stazioni[stazione_assegnata].posti_lavoro_totali && posto_assegnato == -1; i++) {
        switch(sem_lock_nowait(id_sem_seats_operatori[stazione_assegnata], i)) {
            case SEM_SUCCESS:
                posto_assegnato = i;
                break;
            case SEM_ZERO_VAL_ERR:
                break;
            default:
                LOG_ERROR("OPERATORE", "Impossibile bloccare il semaforo della postazione %d alla stazione %s!", i + 1, STAZIONE_TO_STR(stazione_assegnata));
                return 0;
        }
    }

    if(posto_assegnato != -1) {
        LOG_OPR(id_sem_stdout, "Ho preso posizione alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
    } else {
        LOG_OPR(id_sem_stdout, "Tutte le postazioni alla stazione %s sono occupate, mi metto in attesa!", STAZIONE_TO_STR(stazione_assegnata));
    }

    return 1;
}

retcode_t attendi_turno_di_lavoro(void) {
    WNPRequest request = {
        .type = WNP_TYP_PROC_WAIT,
        .client = getpid(),
        .payload = 0
    };

    if(mqueue_send(id_mqueue_seats_operatori[stazione_assegnata], request.type, &request, sizeof(WNPRequest)) != MQUEUE_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile inviare messaggi nella coda degli OPERATORI alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
        return RET_GENERIC_ERR;
    }

    // Controllo di sicurezza
    int sim_status;
    if(!controlla_stato_simulazione(&sim_status)) {
        return RET_GENERIC_ERR;
    }
    if(sim_status != SIM_STATUS_OPEN) {
        LOG_OPR(id_sem_stdout, "Ero in attesa che si liberasse un posto di lavoro ma la mensa e' stata chiusa!");
        return RET_INTERR;
    }

    WNPResponse response;

    //LOG_ERROR("DEBUG", "BLOCCO QUEUE ATTENDI TURNO LAVORO");
    if(mqueue_receive(id_mqueue_seats_operatori[stazione_assegnata], getpid(), &response, sizeof(WNPResponse)) != MQUEUE_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile ricevere messaggi dalla coda degli OPERATORI alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
        return RET_GENERIC_ERR;
    }

    if(response.status_code == WNP_CODE_STOP_WAIT) {
        LOG_OPR(id_sem_stdout, "Ero in attesa che si liberasse un posto di lavoro ma la mensa è stata chiusa!");
        return RET_INTERR;
    }

    LOG_OPR(id_sem_stdout, "Si è liberato il posto %d alla stazione %s!", response.i_sem + 1, STAZIONE_TO_STR(stazione_assegnata));

    //LOG_ERROR("DEBUG", "BLOCCO SEM ATTENDI TURNO LAVORO");
    if(sem_lock(id_sem_seats_operatori[stazione_assegnata], response.i_sem) != SEM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile bloccare il semaforo della postazione %d alla stazione %s!", response.i_sem, STAZIONE_TO_STR(stazione_assegnata));
        return RET_GENERIC_ERR;
    }

    posto_assegnato = response.i_sem;

    return RET_SUCCESS;
}

retcode_t process_request(void) {
    SIPRequest request;
    SIPResponse response;

    // Controllo di sicurezza
    /*int sim_status;
    if(!controlla_stato_simulazione(&sim_status)) {
        return RET_GENERIC_ERR;
    }
    if(sim_status != SIM_STATUS_OPEN) {
        LOG_OPR(id_sem_stdout, "La mensa sta chiudendo. Non accetto piu' UTENTI alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
        return RET_INTERR;
    }*/

    // Attende l'arrivo di un UTENTE
    //LOG_ERROR("DEBUG", "QUEUE SRVC UTENTI");
    if(mqueue_receive(id_mqueue_srvc_utenti[stazione_assegnata], -SIP_TYP_PROC_WAIT, &request, sizeof(SIPRequest)) != MQUEUE_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile ricevere messaggi dalla coda servizio UTENTI alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
        return RET_GENERIC_ERR;
    }

    // Controllo del tipo di richiesta ricevuto
    switch(request.type) {
        case SIP_TYP_INT_SRVC:
            // Il RESPONSABILE ha ordinato di non ricevere più UTENTI
            LOG_OPR(id_sem_stdout, "La mensa sta chiudendo, lascio la postazione %d alla stazione %s!", posto_assegnato + 1, STAZIONE_TO_STR(stazione_assegnata));
            return RET_INTERR;
        case SIP_TYP_COMM_DISRD:
            // Non viene controllata stazione_assegnata per una futura generalizzazione.
            // Al momento il responsabile invia solo alla CASSA il segnale.
            LOG_COMM_DIS(id_sem_stdout, "Non è possibile effettuare i pagamenti automatici!");

            // Simulazione interruzione cassa
            sleep_ns((uint64_t)request.payload * par_aux.n_nano_secs / 60ULL);

            return RET_SUCCESS;
        case SIP_TYP_PROC_WAIT:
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
        LOG_ERROR("OPERATORE", "Impossibile leggere dal segmento di memoria delle stazioni!");
        return RET_GENERIC_ERR;
    }

    response = (SIPResponse){
        .type = request.client,
        .server = getpid(),
        .status_code = SIP_CODE_AVAILABLE,
        .i_sem = posto_assegnato,
        .price = .0
    };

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
    } else {
        int *quant = &stazioni[stazione_assegnata].quant[request.payload];

        if(*quant == QT_INFINITA_PIATTI || *quant > 0) {
            if(*quant > 0) {
                (*quant)--;
            }
        } else {
            response.status_code = SIP_CODE_FINISHED;
        }
    }

    if(shmem_write_release(stazioni, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile scrivere nel segmento di memoria delle stazioni!");
        return RET_GENERIC_ERR;
    }

    // Invio della risposta
    if(mqueue_send(id_mqueue_srvc_utenti[stazione_assegnata], response.type, &response, sizeof(SIPResponse)) != MQUEUE_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile inviare messaggi nella coda servizio UTENTI della stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
        return RET_GENERIC_ERR;
    }

    if(response.status_code == SIP_CODE_AVAILABLE) {
        // Sleep (simulazione dell'esecuzione dell'OPERATORE)
        uint64_t tsleep = (uint64_t)genera_valore_intervallo(stazioni[stazione_assegnata].tempo_medio_servizio, GET_PERCENT_AVG_SRVC(stazione_assegnata)) * par_aux.n_nano_secs / 60ULL;
        sleep_ns(tsleep);

        if(sem_release(id_sem_srvc_utenti[stazione_assegnata], posto_assegnato) != SEM_SUCCESS) {
            LOG_ERROR("OPERATORE", "Impossibile rilasciare il semaforo della postazione %d (servizio UTENTI) alla stazione %s!", posto_assegnato + 1, STAZIONE_TO_STR(stazione_assegnata));
            return RET_GENERIC_ERR;
        }

        LOG_OPR(id_sem_stdout, "L'utente %d ha lasciato la stazione %s!", request.client, STAZIONE_TO_STR(stazione_assegnata));
    } else {
        //LOG_ERROR("DEBUG", "BLOCCO SEM PROCESS REQUEST RILASCIO");
        sem_lock(id_sem_srvc_utenti[stazione_assegnata], posto_assegnato);
    }

    return RET_SUCCESS;
}

retcode_t decisione_pausa(void) {
    if(count_pause >= par_aux.nof_pause) {
        LOG_OPR(id_sem_stdout, "Ho già fatto %d pause oggi, non ne posso fare altre!", count_pause);
        return RET_NO_PAUSE;
    }

    if(!GENERA_PROBABILITA(PROB_VA_IN_PAUSA)) {
        return RET_NO_PAUSE;
    }

    // Controllo se ci sono OPERATORI in attesa
    WNPRequest request;
    WNPResponse response;

    switch(mqueue_receive_nowait(id_mqueue_seats_operatori[stazione_assegnata], -WNP_TYP_PROC_WAIT, &request, sizeof(WNPRequest))) {
        case MQUEUE_SUCCESS:
            // Verifico se il RESPONSABILE ordina di non avvisare altri OPERATORI
            if(request.type == WNP_TYP_INT_RECV) {
                // la mensa è stata chiusa e non è necessario fare pause
                return RET_NO_PAUSE;
            }

            // Notifico all'OPERATORE che ho lasciato il posto di lavoro
            response = (WNPResponse) {
                .type = request.client,
                .server = getpid(),
                .status_code = WNP_CODE_AVAILABLE,
                .i_sem = posto_assegnato
            };

            if(mqueue_send(id_mqueue_seats_operatori[stazione_assegnata], response.type, &response, sizeof(WNPResponse)) != MQUEUE_SUCCESS) {
                LOG_ERROR("OPERATORE", "Impossibile inviare messaggi nella coda degli OPERATORI alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
                return RET_GENERIC_ERR;
            }
            break;

        case MQUEUE_EMPTY_ERR:
            // Non ci sono OPERATORI in attesa (controllo le altre postazioni di lavoro)
            int operatori_attivi = 0;

            for(int i = 0; i < stazioni[stazione_assegnata].posti_lavoro_totali; i++) {
                switch(sem_lock_nowait(id_sem_seats_operatori[stazione_assegnata], i)) {
                    case SEM_SUCCESS:
                        // Posto vuoto -> Rilascia immediatamente il semaforo
                        if(sem_release(id_sem_seats_operatori[stazione_assegnata], i) != SEM_SUCCESS) {
                            LOG_ERROR("OPERATORE", "Impossibile rilasciare il semaforo della postazione %d alla stazione %s!", i + 1, STAZIONE_TO_STR(stazione_assegnata));
                            return RET_GENERIC_ERR;
                        }
                        break;
                    case SEM_ZERO_VAL_ERR:
                        // Non riesce a fare la lock -> la postazione è occupata
                        operatori_attivi++;
                        break;
                    default:
                        LOG_ERROR("OPERATORE", "Impossibile bloccare il semaforo della postazione %d alla stazione %s!", i + 1, STAZIONE_TO_STR(stazione_assegnata));
                        return RET_GENERIC_ERR;
                }
            }

            if(operatori_attivi <= 1) {
                LOG_OPR(id_sem_stdout, "Non posso andare in pausa perchè ci sono solo io alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
                return RET_NO_PAUSE;
            }
            break;

        default:
            LOG_ERROR("OPERATORE", "Impossibile ricevere messaggi dalla coda degli OPERATORI alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
            return RET_GENERIC_ERR;
    }

    count_pause++;

    LOG_OPR(id_sem_stdout, "Vado in pausa dalla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));

    if(sem_release(id_sem_seats_operatori[stazione_assegnata], posto_assegnato) != SEM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile rilasciare il semaforo della postazione %d alla stazione %s!", posto_assegnato + 1, STAZIONE_TO_STR(stazione_assegnata));
        return RET_GENERIC_ERR;
    }

    posto_assegnato = -1;

    // Simulazione tempo di pausa
    uint64_t tempo_pausa = (uint64_t)genera_valore_intervallo(NUM_MIN_PERIODO_PAUSA, PERCENT_PERIODO_PAUSA) * par_aux.n_nano_secs;
    sleep_ns(tempo_pausa);

    return RET_SUCCESS;
}

int main(int argc, char *argv[]) {
    // Impostazione handle dei segnali
    handle_signal(SIGINT, signal_handler);
    handle_signal(SIGTERM, signal_handler);
    handle_signal(SIGTSTP, signal_handler);
    handle_signal(SIGQUIT, signal_handler);
    handle_signal(SIGHUP, signal_handler);
    handle_signal(SIGPIPE, SIG_IGN);

    // DEBUG: Rendo stdout non bufferizzato
    setvbuf(stdout, NULL, _IONBF, 0);

    // Impostazione seme numeri casuali
    srand(time(NULL) ^ getpid());

    if(argc != ARG_COUNT_OPERATORE) {
        LOG_ERROR("OPERATORE", "Numero di argomenti errato! SINOSSI: %s <file_chiave>", argv[0]);
        exit(EXIT_FAILURE);
    }

    ftok_file_path = argv[1];

    if(!load_ipc_resources()) {
        termina_processo();
    }

    if(sem_lock(id_sem_ctrl_operatori, 0) != SEM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile decrementare il semaforo controllo OPERATORI!");
        exit(EXIT_FAILURE);
    }

    LOG_OPR(id_sem_stdout, "Sono stato inizializzato correttamente!");

    int stato_simulazione = SIM_STATUS_INIT_RESPONSABILE;
    while(stato_simulazione != SIM_STATUS_END_SIM) {
        // In attesa del nuovo stato
        //LOG_ERROR("DEBUG", "BLOCCO SEM SIM STATUS");
        if(sem_lock(id_sem_sim_status, IDX_SEGNALA_OPERATORI) != SEM_SUCCESS) {
            LOG_ERROR("OPERATORE", "Impossibile bloccare il semaforo dello stato della simulazione!");
            termina_processo();
        }

        if(!controlla_stato_simulazione(&stato_simulazione)) {
            termina_processo();
        }

        if(stato_simulazione == SIM_STATUS_START_DAY) {
            // Controlla a che stazione sarà assegnato
            OSPRequest request;

            //LOG_ERROR("DEBUG", "BLOCCO QUEUE ASSEGNAZIONE");
            if(mqueue_receive(id_mqueue_assegnazione_operatori, OSP_TYP_ASSIGN_OPR, &request, sizeof(OSPRequest)) != MQUEUE_SUCCESS) {
                LOG_ERROR("OPERATORE", "Impossibile ricevere messaggi dalla coda assegnazioni OPERATORI!");
                termina_processo();
            }

            OSPResponse response = {
                .type = request.client,
                .server = getpid(),
                .status_code = OSP_CODE_SUCCESS
            };

            if(mqueue_send(id_mqueue_assegnazione_operatori, response.type, &response, sizeof(OSPResponse)) != MQUEUE_SUCCESS) {
                LOG_ERROR("OPERATORE", "Impossibile inviare messaggi nella coda assegnazioni OPERATORI!");
                termina_processo();
            }

            stazione_assegnata = request.payload;
            LOG_OPR(id_sem_stdout, "Sono stato assegnato alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));

            if(!cerca_posto_lavoro()) {
                termina_processo();
            }
            continue;
        }

        if(stato_simulazione == SIM_STATUS_END_DAY) {
            if(posto_assegnato == -1) {
                continue;
            }

            if(sem_release(id_sem_seats_operatori[stazione_assegnata], posto_assegnato) != SEM_SUCCESS) {
                LOG_ERROR("OPERATORE", "Impossibile rilasciare il semaforo della postazione %d alla stazione %s!", posto_assegnato + 1, STAZIONE_TO_STR(stazione_assegnata));
                termina_processo();
            }

            continue;
        }

        while(stato_simulazione == SIM_STATUS_OPEN) {
            // Controllo di sicurezza sul cambiamento dello stato della simulazione
            if(!controlla_stato_simulazione(&stato_simulazione)) {
                termina_processo();
            }
            
            if(stato_simulazione != SIM_STATUS_OPEN) {
                break;
            }

            if(posto_assegnato == -1) {
                switch(attendi_turno_di_lavoro()) {
                    case RET_SUCCESS:
                        break;
                    case RET_INTERR:
                        continue;
                    default:
                        termina_processo();
                }
            }

            switch(process_request()) {
                case RET_SUCCESS:
                    break;
                case RET_INTERR:
                    continue;
                default:
                    termina_processo();
            }

            switch(decisione_pausa()) {
                case RET_SUCCESS:
                    break;
                case RET_NO_PAUSE:
                    break;
                default:
                    termina_processo();
            }
        }
    }

    if(sem_lock(id_sem_ctrl_operatori, 0) != SEM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile decrementare il semaforo controllo OPERATORI!");
        exit(EXIT_FAILURE);
    }

    LOG_OPR(id_sem_stdout, "Sono stato terminato correttamente!");

    return EXIT_SUCCESS;
}
