#include <utility.h>
#include <stazione_distribuzione.h>

#include <ipc/shared_memory.h>
#include <ipc/semaphores.h>
#include <ipc/message_queue.h>

// --- GLOBALI ---
static char *ftok_file_path = NULL;

static const char *label = NULL;

static AuxParams par_aux;

// --- RISORSE IPC ---
// Segmenti di memoria condivisa
static shmem_seg shmem_sim_status  = EMPTY_SHMEM_SEG;
static shmem_seg shmem_par_aux     = EMPTY_SHMEM_SEG;

// Id dei semafori
static int id_sem_stdout         = -1;
static int id_sem_sim_status     = -1;
static int id_sem_ctrl_terminali = -1;
static int id_sem_risorsa        = -1;

// Id delle code messaggi
static int id_mqueue_comunicazioni_resp = -1;
static int id_mqueue_risorsa            = -1;

// --- FUNZIONI ---
// Comunica al responsabile la terminazione inaspettata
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

// Carica le risorse IPC utili al processo terminale
int load_ipc_resources(void) {
    if(shmem_get_ro(ftok_file_path, KEY_SHMEM_STATO_SIMULAZIONE, &shmem_sim_status) != SHM_SUCCESS) {
        LOG_ERROR("TERMINALE", "Impossibile collegarsi alla memoria condivisa dello stato della simulazione!");
        return 0;
    }

    if(shmem_get_ro(ftok_file_path, KEY_SHMEM_PARAMETRI_AUSILIARI, &shmem_par_aux) != SHM_SUCCESS) {
        LOG_ERROR("TERMINALE", "Impossibile collegarsi alla memoria condivisa dei parametri ausiliari!");
        return 0;
    }
    if(shmem_read(&par_aux, &shmem_par_aux) != SHM_SUCCESS) {
        LOG_ERROR("TERMINALE", "Impossibile leggere la memoria condivisa dei parametri ausiliari!");
        return 0;
    }

    id_sem_stdout = sem_get(ftok_file_path, KEY_SEM_STDOUT);
    if(id_sem_stdout == -1) {
        LOG_ERROR("TERMINALE", "Impossibile collegarsi al semaforo di controllo STDOUT!");
        return 0;
    }

    id_sem_sim_status = sem_get(ftok_file_path, KEY_SEM_STATO_SIMULAZIONE);
    if(id_sem_sim_status == -1) {
        LOG_ERROR("TERMINALE", "Impossibile collegarsi al semaforo di controllo stato simulazione!");
        return 0;
    }

    id_sem_ctrl_terminali = sem_get(ftok_file_path, KEY_SEM_CTRL_TERMINALI);
    if(id_sem_ctrl_terminali == -1) {
        LOG_ERROR("TERMINALE", "Impossibile collegarsi al semaforo di controllo TERMINALI!");
        return 0;
    }

    if(strequals(label, TERM_LABEL_TICKET)) {
        id_sem_risorsa = sem_get(ftok_file_path, KEY_SEM_TICKET_UTENTI);
    } else if(strequals(label, TERM_LABEL_TABLES)) {
        id_sem_risorsa = sem_get(ftok_file_path, KEY_SEM_TAVOLI);
    }
    if(id_sem_risorsa == -1) {
        LOG_ERROR("TERMINALE", "Impossibile collegarsi al semaforo di controllo %s!", label);
        return 0;
    }

    id_mqueue_comunicazioni_resp = mqueue_get(ftok_file_path, KEY_MQUEUE_COMUNICAZIONI_RESP);
    if(id_mqueue_comunicazioni_resp == -1) {
        LOG_ERROR("TERMINALE", "Impossibile collegarsi alla coda messaggi delle comunicazioni con il RESPONSABILE!");
        return 0;
    }

    if(strequals(label, TERM_LABEL_TICKET)) {
        id_mqueue_risorsa = mqueue_get(ftok_file_path, KEY_MQUEUE_TICKET_UTENTI);
    } else if(strequals(label, TERM_LABEL_TABLES)) {
        id_mqueue_risorsa = mqueue_get(ftok_file_path, KEY_MQUEUE_TAVOLI);
    }
    if(id_mqueue_risorsa == -1) {
        LOG_ERROR("TERMINALE", "Impossibile collegarsi alla coda messaggi controllo %s!", label);
        return 0;
    }

    return 1;
}

// Funzione che il terminale esegue mentre la mensa e' aperta
int esegui_task_terminale(void) {
    int stato_simulazione;

    for(;;) {
        // Controllo dello stato della simulazione
        if(shmem_read(&stato_simulazione, &shmem_sim_status) != SHM_SUCCESS) {
            LOG_ERROR("TERMINALE", "Impossibile leggere dalla memoria condivisa dello stato della simulazione!");
            return 0;
        }

        // Condizione di uscita
        if(stato_simulazione != SIM_STATUS_OPEN) {
            break;
        }

        SIPRequest request;
        SIPResponse response;

        // Attesa della prossima richiesta
        if(mqueue_receive(id_mqueue_risorsa, -SIP_TYP_PROC_WAIT, &request, sizeof(request)) != MQUEUE_SUCCESS) {
            LOG_ERROR("TERMINALE", "Impossibile ricevere messaggi dalla coda controllo %s!", label);
            return 0;
        }

        // Controllo se il responsabile ha fermato il TERMINALE
        if(request.type == SIP_TYP_INT_SRVC) {
            break;
        }

        // Lavoro del terminale dei tavoli
        if(strequals(label, TERM_LABEL_TABLES)) {
            // Blocco il terminale finche' non si libera un numero di posti
            // pari al numero richiesto.
            // Nel caso venga chiusa la mensa gli utenti vengono congedati prima
            for(int64_t k = 0; k < request.payload; k++) {
                if(sem_lock(id_sem_risorsa, 0) != SEM_SUCCESS) {
                    LOG_ERROR("TERMINALE", "Errore decremento semaforo tavoli!");
                    return 0;
                }
            }
        }

        // Costruzione risposta per l'utente
        response.type = request.client;
        response.server = getpid();
        response.status_code = SIP_CODE_AVAILABLE;
        response.time_served = time_ns();

        // Invio risposta
        if(mqueue_send(id_mqueue_risorsa, response.type, &response, sizeof(response)) != MQUEUE_SUCCESS) {
            LOG_ERROR("TERMINALE", "Impossibile inviare messaggi nella coda controllo %s!", label);
            return 0;
        }

        // Lavoro del terminale della timbratrice
        if(strequals(label, TERM_LABEL_TICKET)) {
            // Simulazione tempo di validazione del biglietto
            sleep_ns((uint64_t)par_aux.avg_srvc_ticket * par_aux.n_nano_secs / 60ULL);

            // Rilascio dell'utente
            if(sem_release(id_sem_risorsa, 0) != SEM_SUCCESS) {
                LOG_ERROR("TERMINALE", "Errore rilascio semaforo timbratrice!");
                return 0;
            }
        }
    }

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

    // Acquisizione dei parametri della riga di comando
    if(argc != ARG_COUNT_TERMINALE) {
        LOG_ERROR("TERMINALE", "Numero di argomenti errato! SINOSSI: %s <file_chiave> <label>", argv[0]);
        exit(EXIT_FAILURE);
    }

    ftok_file_path = argv[1];
    label = argv[2];

    // Caricamenti risorse IPC
    if(!load_ipc_resources()) {
        exit(EXIT_FAILURE);
    }

    // Segnalazione al responsabile dell'avvenuta inizializzazione
    if(sem_lock(id_sem_ctrl_terminali, 0) != SEM_SUCCESS) {
        LOG_ERROR("TERMINALE", "Impossibile decrementare il semaforo controllo dei TERMINALI!");
        exit(EXIT_FAILURE);
    }

    LOG_TER(id_sem_stdout, "TERMINALE ID %d %s ONLINE!", getpid(), label);



    int stato_simulazione = SIM_STATUS_INIT_RESPONSABILE;
    int stato_precedente = SIM_STATUS_INIT_RESPONSABILE;
    while(stato_simulazione != SIM_STATUS_END_SIM) {
        // Attesa del prossimo stato della simulazione
        do {
            if(sem_lock(id_sem_sim_status, IDX_SEGNALA_TERMINALI) != SEM_SUCCESS) {
                LOG_ERROR("TERMINALE", "Errore blocco semaforo stato simulazione!");
                termina_processo();
            }

            // Lettura valore stato simulazione memoria condivisa
            if(shmem_read(&stato_simulazione, &shmem_sim_status) != SHM_SUCCESS) {
                LOG_ERROR("TERMINALE", "Errore lettura memoria condivisa stato simulazione!");
                termina_processo();
            }
        } while(stato_simulazione == stato_precedente);

        stato_precedente = stato_simulazione;

        // Macchina a stati del terminale
        switch(stato_simulazione) {
            case SIM_STATUS_START_DAY:
                break;

            case SIM_STATUS_OPEN:
                if(!esegui_task_terminale()) {
                    termina_processo();
                }
                break;

            case SIM_STATUS_CLOSE:
                break;

            case SIM_STATUS_END_DAY:
                break;

            default:
                break;
        }
    }

    // Avviso il responsabile della corretta terminazione
    if(sem_lock(id_sem_ctrl_terminali, 0) != SEM_SUCCESS) {
        LOG_ERROR("TERMINALE", "Impossibile decrementare il semaforo controllo dei TERMINALI!");
        exit(EXIT_FAILURE);
    }

    LOG_TER(id_sem_stdout, "TERMINALE ID %d %s OFFLINE!", getpid(), label);

    return EXIT_SUCCESS;
}
