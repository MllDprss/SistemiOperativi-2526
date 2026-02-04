#include <utility.h>
#include <stazione_distribuzione.h>

#include <ipc/shared_memory.h>
#include <ipc/message_queue.h>

// Valore massimo STOP_DURATION (5 ore)
#define MAX_STOP_DURATION (60 * 60 * 5)

int main(int argc, char *argv[]) {
    Stazione stazioni[NUM_STAZIONI_DISTRIBUZIONE];
    char *ftok_file_path = NULL;

    shmem_seg shmem_stazioni = EMPTY_SHMEM_SEG;
    int id_mqueue_utenti_cassa = -1;

    int STOP_DURATION = -1;

    // Controllo numero di argomenti linea di comando
    if(argc != ARG_COUNT_COMM_DISORDER) {
        LOG_ERROR("COMMUNICATION DISORDER", "Numero di argomenti errato! SINOSSI: %s <file_chiave> STOP_DURATION", argv[0]);
        return EXIT_FAILURE;
    }

    ftok_file_path = argv[1];

    // Conversione e controllo terzo argomento (valore di STOP_DURATION)
    if(!string_to_int(argv[2], (int *)&STOP_DURATION)) {
        LOG_ERROR("OPERATORE", "Valore di STOP_DURATION (%s) non valido!", argv[2]);
        return EXIT_FAILURE;
    }

    // Controllo valore STOP_DURATION
    if(STOP_DURATION <= 0 || STOP_DURATION > MAX_STOP_DURATION) {
        LOG_ERROR("COMMUNICATION_DISORDER", "Il valore di STOP_DURATION deve essere fra 1 e %d secondi!", MAX_STOP_DURATION);
        return EXIT_FAILURE;
    }

    // Get risorse IPC
    if(shmem_get_ro(ftok_file_path, KEY_SHMEM_STAZIONI, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("COMMUNICATION DISORDER", "Impossibile collegarsi al segmento di memoria delle stazioni!");
        return EXIT_FAILURE;
    }

    id_mqueue_utenti_cassa = mqueue_get(ftok_file_path, KEY_MQUEUE_UTENTI_CASSA);
    if(id_mqueue_utenti_cassa == -1) {
        LOG_ERROR("COMMUNICATION DISORDER", "Impossibile collegarsi alla coda messaggi della stazione CASSA!");
        return EXIT_FAILURE;
    }

    // Lettura parametri necessari per bloccare la CASSA
    if(shmem_read(&stazioni, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("COMMUNICATION DISORDER", "Impossibile leggere dal segmento di memoria delle stazioni!");
        return EXIT_FAILURE;
    }

    // Invio dei messaggi che bloccano la cassa
    UORequest request;

    // Costruzione richiesta fasulla
    request.piatto = STOP_DURATION;

    LOG_COMM_DIS("Interruzione servizio della stazione CASSA per %d secondi!", STOP_DURATION);

    for(int i = 0; i < stazioni[TS_CASSA].posti_lavoro_totali; i++) {
        if(mqueue_send(id_mqueue_utenti_cassa, MQUEUE_PROT_COMM_DISORDER, &request, sizeof(UORequest)) != MQUEUE_SUCCESS) {
            LOG_ERROR("COMMUNICATION DISORDER", "Impossibile inviare messaggi nella coda della stazione CASSA!");
            return EXIT_FAILURE;
        }
    }

    return EXIT_SUCCESS;
}