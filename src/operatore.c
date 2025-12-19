#include <utility.h>

#include <ipc/semaphores.h>
#include <ipc/shared_memory.h>

char *stazione_assegnata = NULL;
char *ftok_file_path = NULL;

ParametriSim par;
shmem_seg shmem_pars = {-1, (void *)-1, 0, -1};

void start_sim_handler(int sig) {
    (void)sig;

    if(!equals(stazione_assegnata, "PRIMI")) {
        LOG("OPERATORE", "Non sono assegnato alla stazione!");
        exit(EXIT_SUCCESS);
    }

    int id_sem_wk_seats_primi = sem_get(ftok_file_path, ID_SEM_WK_SEATS_PRIMI);
    if(id_sem_wk_seats_primi == -1) {
        LOG_ERROR("OPERATORE", "Impossibile recuperare id semaforo controllo postazioni primi!");
        exit(EXIT_FAILURE);
    }

    LOG("OPERATORE", "Cerco un posto disponibile nella stazione primi!");

    shmem_get(ftok_file_path, ID_SHMEM_PARAMS, &shmem_pars);
    shmem_read(&par, 1, sizeof(ParametriSim), &shmem_pars);

    int found = 0;
    for(int k = 0; k < par.NOF_WK_SEATS_PRIMI; k++) {
        if(sem_lock(id_sem_wk_seats_primi, k)) {
            found = 1;
            break;
        } else {
            LOG("OPERATORE", "Postazione occupata, passo alla prossima!");
        }
    }

    if(found) {
        LOG("OPERATORE", "Ho preso posizione alla stazione primi!");
    } else {
        LOG("OPERATORE", "Tutte le postazioni sono occupate, mi metto in attesa!");
    }

    exit(EXIT_SUCCESS);
}

int main(int argc, char *argv[]) {
    signal(SIGSTARTSIM, start_sim_handler);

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

    ftok_file_path = argv[1];
    stazione_assegnata = argv[2];

    LOG("OPERATORE", "Operatore correttamente assegnato a stazione %s!", stazione_assegnata);

    raise(SIGSTOP);
    pause();

    return EXIT_SUCCESS;
}
