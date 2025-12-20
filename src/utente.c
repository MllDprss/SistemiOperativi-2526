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
    struct sigaction sa;

    sa.sa_handler = handle_signal;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    sigaction(SIG_START_DAY, &sa, NULL);
    sigaction(SIG_OPEN, &sa, NULL);
    sigaction(SIG_CLOSE, &sa, NULL);

    sa.sa_handler = SIG_IGN;
    sigaction(SIG_START_DAY, &sa, NULL);
    sigaction(SIG_END_DAY, &sa, NULL);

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
