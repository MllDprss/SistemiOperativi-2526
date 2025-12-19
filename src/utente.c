#include <utility.h>

#include <ipc/semaphores.h>

//void start_sim_handler(int sig) {
//    LOG("UTENTE", "Ho ricevuto il segnale %d!", sig);
//    exit(EXIT_SUCCESS);
//}

int main(int argc, char *argv[]) {
    //signal(SIGSTARTSIM, start_sim_handler);

    if(argc != ARG_COUNT_UTENTE) {
        LOG_ERROR("UTENTE", "Numero di argomenti errato! SINOSSI -> %s <file_chiave>", argv[0]);
        exit(EXIT_FAILURE);
    }

    int id_sem_ctrl_utenti = sem_get(argv[1], ID_SEM_CTRL_UTENTI);
    if(id_sem_ctrl_utenti == -1) {
        LOG_ERROR("UTENTE", "Id del semaforo di controllo non valido!");
        exit(EXIT_FAILURE);
    }

    sem_lock(id_sem_ctrl_utenti, 0);

    //LOG("UTENTE", "Utente inizializzato!");

    //raise(SIGSTOP);
    //pause();

    return EXIT_SUCCESS;
}
