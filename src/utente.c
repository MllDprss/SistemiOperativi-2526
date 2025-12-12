#include <utility.h>

#define ARGC_COUNT 2

int main(int argc, char *argv[]) {
    if(argc != ARGC_COUNT_UTENTE) {
        LOG_ERROR("UTENTE", "Numero di argomenti errato!");
        LOG_ERROR("UTENTE", "SINOSSI -> %s <sem_ctl_id>", argv[0]);
        exit(EXIT_FAILURE);
    }

    int sem_id;
    if(!string_to_int(argv[1], &sem_id)) {
        LOG_ERROR("UTENTE", "Id del semaforo di controllo non valido!");
        exit(EXIT_FAILURE);
    }

    sem_lock(sem_id, 0);
    LOG("UTENTE", "Semaforo decrementato!");

    return EXIT_SUCCESS;
}