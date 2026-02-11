#include <utility.h>

#include <ipc/semaphores.h>
#include <ipc/message_queue.h>

// Valore massimo aggiunta utenti
#define MAX_N_NEW_USERS 20

int main(int argc, char *argv[]) {
    char *ftok_file_path = NULL;

    int id_sem_stdout = -1;
    int id_mqueue_comunicazioni_resp = -1;

    int N_NEW_USERS = -1;

    // Controllo numero di argomenti linea di comando
    if(argc != ARG_COUNT_ADD_NEW_USERS) {
        LOG_ERROR("ADD NEW USERS", "Numero di argomenti errato! SINOSSI: %s <file_chiave> N_NEW_USERS", argv[0]);
        exit(EXIT_FAILURE);
    }

    ftok_file_path = argv[1];

    // Conversione e controllo terzo argomento (valore di N_NEW_USERS)
    if(!string_to_int(argv[2], (int *)&N_NEW_USERS)) {
        LOG_ERROR("ADD NEW USERS", "Valore di N_NEW_USERS (%s) non valido!", argv[2]);
        exit(EXIT_FAILURE);
    }

    // Controllo valore N_NEW_USERS
    if(N_NEW_USERS <= 0 || N_NEW_USERS > MAX_N_NEW_USERS) {
        LOG_ERROR("ADD NEW USERS", "Il valore di N_NEW_USERS deve essere fra 1 e %d UTENTI!", MAX_N_NEW_USERS);
        exit(EXIT_FAILURE);
    }

    // Get risorse IPC necessarie
    // Semaforo mutex stdout
    id_sem_stdout = sem_get(ftok_file_path, KEY_SEM_STDOUT);
    if(id_sem_stdout == -1) {
        LOG_ERROR("ADD NEW USERS", "Impossibile collegarsi al semaforo di controllo dello STDOUT!");
        exit(EXIT_FAILURE);
    }


    // Coda comunicazioni RESPONSABILE MENSA
    id_mqueue_comunicazioni_resp = mqueue_get(ftok_file_path, KEY_MQUEUE_COMUNICAZIONI_RESP);
    if(id_mqueue_comunicazioni_resp == -1) {
        LOG_ERROR("ADD NEW USERS", "Impossibile collegarsi alla coda messaggi per la comunicazione con il RESPONSABILE MENSA!");
        exit(EXIT_FAILURE);
    }

    // Comunico al RESPONSABILE che deve creare nuovi utenti
    MCPRequest request = {
        .type = MCP_TYP_NEW_USRS,
        .client = getpid(),
        .payload = N_NEW_USERS
    };

    if(mqueue_send(id_mqueue_comunicazioni_resp, request.type, &request, sizeof(MCPRequest)) != MQUEUE_SUCCESS) {
        LOG_ERROR("ADD NEW USERS", "Impossibile inviare messaggi nella coda per la comunicazione con il RESPONSABILE MENSA!");
        exit(EXIT_FAILURE);
    }

    // Attendo risposta dal RESPONSABILE
    MCPResponse response;

    if(mqueue_receive(id_mqueue_comunicazioni_resp, getpid(), &response, sizeof(MCPResponse)) != MQUEUE_SUCCESS) {
        LOG_ERROR("ADD NEW USERS", "Impossibile ricevere messaggi dalla coda per la comunicazione con il RESPONSABILE MENSA!");
        exit(EXIT_FAILURE);
    }

    switch(response.status_code) {
        case MCP_CODE_SUCCESS:
            LOG_NEW_USRS(id_sem_stdout, "Sono stati creati %d nuovi UTENTI!", N_NEW_USERS);
            break;
        case MCP_CODE_OVERTIME:
            LOG_NEW_USRS(id_sem_stdout, "In questo momento non è possibile creare nuovi UTENTI!");
            break;
        case MCP_CODE_ERROR:
            LOG_ERROR("ADD NEW USERS", "Errore durante la creazione dei nuovi UTENTI!");
            exit(EXIT_FAILURE);
        default:
            break;
    }

    return EXIT_SUCCESS;
}
