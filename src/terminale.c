#include <utility.h>
#include <stazione_distribuzione.h>

#include <ipc/shared_memory.h>
#include <ipc/semaphores.h>
#include <ipc/message_queue.h>

// --- GLOBALI ---
char *ftok_file_path = NULL;

AuxParams par_aux;

// --- RISORSE IPC ---
// Segmenti di memoria condivisa
shmem_seg shmem_sim_status  = EMPTY_SHMEM_SEG;
shmem_seg shmem_par_aux     = EMPTY_SHMEM_SEG;

// Id dei semafori
int id_sem_stdout         = -1;
int id_sem_sim_status     = -1;
int id_sem_ctrl_terminali = -1;
int id_sem_risorsa        = -1;

// Id delle code messaggi
int id_mqueue_comunicazioni_resp = -1;
int id_mqueue_risorsa            = -1;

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

// Carica le risorse IPC utili al processo OPERATORE
int load_ipc_resources(const char *label) {
    shmem_get_ro(ftok_file_path, KEY_SHMEM_SIM_STATUS, &shmem_sim_status);
    shmem_get_ro(ftok_file_path, KEY_SHMEM_PARAMETRI_AUSILIARI, &shmem_par_aux);
    shmem_read(&par_aux, &shmem_par_aux);

    id_sem_stdout = sem_get(ftok_file_path, KEY_SEM_STDOUT);
    id_sem_sim_status = sem_get(ftok_file_path, KEY_SEM_SIM_STATUS);
    id_sem_ctrl_terminali = sem_get(ftok_file_path, KEY_SEM_CTRL_TERMINALI);

    if(strequals(label, TERM_LABEL_TICKET)) {
        id_sem_risorsa = sem_get(ftok_file_path, KEY_SEM_TICKET_UTENTI);
    } else if(strequals(label, TERM_LABEL_TABLES)) {
        id_sem_risorsa = sem_get(ftok_file_path, KEY_SEM_TABLE_SEATS);
    }

    id_mqueue_comunicazioni_resp = mqueue_get(ftok_file_path, KEY_MQUEUE_COMUNICAZIONI_RESP);

    if(strequals(label, TERM_LABEL_TICKET)) {
        id_mqueue_risorsa = mqueue_get(ftok_file_path, KEY_MQUEUE_TICKET_UTENTI);
    } else if(strequals(label, TERM_LABEL_TABLES)) {
        id_mqueue_risorsa = mqueue_get(ftok_file_path, KEY_MQUEUE_TABLE_SEATS);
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

    if(argc != ARG_COUNT_TERMINALE) {
        LOG_ERROR("TERMINALE", "Numero di argomenti errato! SINOSSI: %s <file_chiave> <label>", argv[0]);
        exit(EXIT_FAILURE);
    }

    ftok_file_path = argv[1];

    if(!load_ipc_resources(argv[2])) {
        exit(EXIT_FAILURE);
    }

    if(sem_lock(id_sem_ctrl_terminali, 0) != SEM_SUCCESS) {
        LOG_ERROR("TERMINALE", "Impossibile decrementare il semaforo controllo dei TERMINALI!");
        exit(EXIT_FAILURE);
    }

    LOG_TER(id_sem_stdout, "TERMINALE ID %d %s ONLINE!", getpid(), argv[2]);

    int stato_simulazione = SIM_STATUS_INIT_RESPONSABILE;
    while(stato_simulazione != SIM_STATUS_END_SIM) {
        if(sem_lock(id_sem_sim_status, IDX_SEGNALA_TERMINALI) != SEM_SUCCESS) {
            LOG_ERROR("TERMINALE", "Impossibile bloccare il semaforo dello stato della simulazione!");
            termina_processo();
        }

        // Lettura valore stato memoria condivisa
        if(shmem_read(&stato_simulazione, &shmem_sim_status) != SHM_SUCCESS) {
            LOG_ERROR("UTENTE", "Impossibile leggere dalla memoria condivisa dello stato della simulazione!");
            termina_processo();
        }

        switch(stato_simulazione) {
            case SIM_STATUS_START_DAY:
                break;

            case SIM_STATUS_OPEN:
                for(;;) {
                    // Lettura valore stato memoria condivisa
                    if(shmem_read(&stato_simulazione, &shmem_sim_status) != SHM_SUCCESS) {
                        LOG_ERROR("UTENTE", "Impossibile leggere dalla memoria condivisa dello stato della simulazione!");
                        termina_processo();
                    }

                    if(stato_simulazione != SIM_STATUS_OPEN) {
                        break;
                    }

                    SIPRequest request;
                    SIPResponse response;

                    mqueue_receive(id_mqueue_risorsa, -SIP_TYP_PROC_WAIT, &request, sizeof(request));

                    if(request.type == SIP_TYP_INT_SRVC) {
                        break;
                    }

                    response.type = request.client;
                    response.server = getpid();
                    response.status_code = SIP_CODE_AVAILABLE;
                    response.time_served = time_ns();

                    mqueue_send(id_mqueue_risorsa, response.type, &response, sizeof(response));

                    if(strequals(argv[2], TERM_LABEL_TICKET)) {
                        sleep_ns(60);
                        sem_release(id_sem_risorsa, 0);
                    } else if(strequals(argv[2], TERM_LABEL_TABLES)) {
                        sem_lock(id_sem_risorsa, 0);
                    }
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

    if(sem_lock(id_sem_ctrl_terminali, 0) != SEM_SUCCESS) {
        LOG_ERROR("TERMINALE", "Impossibile decrementare il semaforo controllo dei TERMINALI!");
        exit(EXIT_FAILURE);
    }

    LOG_TER(id_sem_stdout, "TERMINALE ID %d %s OFFLINE!", getpid(), argv[2]);

    return EXIT_SUCCESS;
}
