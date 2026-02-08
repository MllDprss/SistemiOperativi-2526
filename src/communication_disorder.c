#include <utility.h>

#include <ipc/semaphores.h>
#include <ipc/message_queue.h>

// Valore massimo STOP_DURATION (3 ore)
#define MAX_STOP_DURATION (60 * 60 * 3)

int main(int argc, char *argv[]) {
    char *ftok_file_path = NULL;

    int id_sem_stdout = -1;
    int id_mqueue_comunicazioni_resp = -1;

    int STOP_DURATION = -1;

    // Controllo numero di argomenti linea di comando
    if(argc != ARG_COUNT_COMM_DISORDER) {
        LOG_ERROR("COMMUNICATION DISORDER", "Numero di argomenti errato! SINOSSI: %s <file_chiave> STOP_DURATION", argv[0]);
        exit(EXIT_FAILURE);
    }

    ftok_file_path = argv[1];

    // Conversione e controllo terzo argomento (valore di STOP_DURATION)
    if(!string_to_int(argv[2], (int *)&STOP_DURATION)) {
        LOG_ERROR("COMMUNICATION DISORDER", "Valore di STOP_DURATION (%s) non valido!", argv[2]);
        exit(EXIT_FAILURE);
    }

    // Controllo valore STOP_DURATION
    if(STOP_DURATION <= 0 || STOP_DURATION > MAX_STOP_DURATION) {
        LOG_ERROR("COMMUNICATION DISORDER", "Il valore di STOP_DURATION deve essere fra 1 e %d secondi!", MAX_STOP_DURATION);
        exit(EXIT_FAILURE);
    }

    // Get risorse IPC necessarie 
    // Semaforo mutex stdout
    id_sem_stdout = sem_get(ftok_file_path, KEY_SEM_STDOUT);
    if(id_sem_stdout == -1) {
        LOG_ERROR("COMMUNICATION DISORDER", "Impossibile collegarsi al semaforo di controllo dello STDOUT!");
        exit(EXIT_FAILURE);
    }

    // Coda comunicazioni RESPONSABILE MENSA
    id_mqueue_comunicazioni_resp = mqueue_get(ftok_file_path, KEY_MQUEUE_COMUNICAZIONI_RESP);
    if(id_mqueue_comunicazioni_resp == -1) {
        LOG_ERROR("COMMUNICATION DISORDER", "Impossibile collegarsi alla coda messaggi per la comunicazione con il RESPONSABILE MENSA!");
        exit(EXIT_FAILURE);
    }

    // Comunico al RESPONSABILE che deve inviare il COMMUNICATION DISORDER
    MCPRequest request = {
        .type = MCP_TYP_COMM_DISRD,
        .client = getpid(),
        .payload = STOP_DURATION
    };

    if(mqueue_send(id_mqueue_comunicazioni_resp, request.type, &request, sizeof(MCPRequest)) != MQUEUE_SUCCESS) {
        LOG_ERROR("COMMUNICATION DISORDER", "Impossibile inviare messaggi nella coda per la comunicazione con il RESPONSABILE MENSA!");
        exit(EXIT_FAILURE);
    }

    // Attendo risposta dal RESPONSABILE
    MCPResponse response;

    if(mqueue_receive(id_mqueue_comunicazioni_resp, getpid(), &response, sizeof(MCPResponse)) != MQUEUE_SUCCESS) {
        LOG_ERROR("COMMUNICATION DISORDER", "Impossibile ricevere messaggi dalla coda per la comunicazione con il RESPONSABILE MENSA!");
        exit(EXIT_FAILURE);
    }

    switch(response.status_code) {
        case MCP_CODE_SUCCESS:
            LOG_COMM_DIS(id_sem_stdout, "Interruzione servizio della stazione CASSA per %d secondi!", STOP_DURATION);
            break;
        case MCP_CODE_OVERTIME:
            LOG_COMM_DIS(id_sem_stdout, "In questo momento non è possibile inviare il COMMUNICATION DISORDER!");
            break;
        case MCP_CODE_ERROR:
            LOG_ERROR("COMMUNICATION DISORDER", "Errore durante l'invio del COMMUNICATION DISORDER!");
            exit(EXIT_FAILURE);
        default:
            break;
    }

    return EXIT_SUCCESS;
}
