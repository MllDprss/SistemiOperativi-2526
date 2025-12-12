#include <utility.h>

int main(int argc, char *argv[]) {
    if(argc != ARGC_COUNT_OPERATORE) {
        LOG_ERROR("OPERATORE", "Numero di argomenti errato!");
        LOG_ERROR("OPERATORE", "SINOSSI: %s <stazione_assegnata> <sem_ctl_id>", argv[0]);
        exit(EXIT_FAILURE);
    }

    int sem_id;

    if(!string_to_int(argv[2], &sem_id)) {
        LOG_ERROR("OPERATORE", "Id del semaforo di controllo non valido!");
        exit(EXIT_FAILURE);
    }

    sem_lock(sem_id, 0);

    LOG("OPERATORE", "Sono assegnato a %s!", argv[1]);

    return EXIT_SUCCESS;
}