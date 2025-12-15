#include <utility.h>

int main(int argc, char *argv[]) {
    if(argc != ARG_COUNT_OPERATORE) {
        LOG_ERROR("OPERATORE", "Numero di argomenti errato! SINOSSI: %s <file_chiave> <stazione>", argv[0]);
        exit(EXIT_FAILURE);
    }

    int id_sem_ctrl_operatori = sem_get(argv[1], ID_SEM_CTRL_OPERATORI);
    if(id_sem_ctrl_operatori == -1) {
        LOG_ERROR("OPERATORE", "Id del semaforo di controllo non valido!");
        exit(EXIT_FAILURE);
    }

    sem_lock(id_sem_ctrl_operatori, 0);

    LOG("OPERATORE", "Operatore correttamente assegnato a stazione %s!", argv[2]);

    return EXIT_SUCCESS;
}