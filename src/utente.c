#include <utility.h>

#include <ipc/semaphores.h>

volatile int fase = 1;
volatile int simulazione_terminata = 0;

void handle_signal(int sig) {
    if(sig == SIG_END_SIM) {
        simulazione_terminata = 1;
        return;
    }

    fase = sig;
}

int main(int argc, char *argv[]) {
    signal(SIG_START_DAY, SIG_IGN);
    signal(SIG_END_DAY, SIG_IGN);
    signal(SIG_OPEN, handle_signal);
    signal(SIG_CLOSE, handle_signal);
    signal(SIG_END_SIM, handle_signal);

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

    LOG_USR("Utente inizializzato!");

    raise(SIGSTOP);

    while(1) {
        pause();

        if(simulazione_terminata) {
            break;
        }

        if(fase == SIG_CLOSE) {
            LOG_USR("Sono sazio!");
            continue;
        }

        LOG_USR("HO FAME!!!");
    }

    LOG_USR("Addio");

    return EXIT_SUCCESS;
}
