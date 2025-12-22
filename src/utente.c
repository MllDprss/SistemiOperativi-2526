#include <time.h>

#include <utility.h>
#include <stazione_distribuzione.h>

#include <ipc/message_queue.h>
#include <ipc/semaphores.h>
#include <ipc/shared_memory.h>

Stazione stazioni[NUM_STAZIONI_DISTRIBUZIONE];
shmem_seg shmem_stazioni = {-1, (void *)-1, 0, -1};

int id_coda_primi = -1;

volatile int fase = 1;
volatile int simulazione_terminata = 0;

void handle_signal(int sig) {
    if(sig == SIG_END_SIM) {
        simulazione_terminata = 1;
        return;
    }

    fase = sig;
}

void scegli_piatti() {
    shmem_read(stazioni, 4, sizeof(Stazione), &shmem_stazioni);

    int *prior_primi = (int *)malloc(sizeof(int) * stazioni[PRIMI].num_piatti);
    for(int k = 0; k < stazioni[PRIMI].num_piatti; k++) {
        prior_primi[k] = rand();
    }

    int num_primi = rand() % stazioni[PRIMI].num_piatti + 1;

    LOG_USR("Ho scelto %d primi piatti!", num_primi);

    int *primi = (int *)malloc(sizeof(int) * num_primi);
    for(int k = 0; k < num_primi; k++) {
        primi[k] = rand() % stazioni[PRIMI].num_piatti;

        LOG_USR("Ordino un piatto di %s!", stazioni[PRIMI].piatti[primi[k]]);

        if(stazioni[PRIMI].quant[primi[k]] > 0) {
            stazioni[PRIMI].quant[primi[k]]--;
            shmem_write(stazioni, 4, sizeof(Stazione), &shmem_stazioni);
            LOG_USR("Ho preso un piatto di %s!", stazioni[PRIMI].piatti[primi[k]]);
        } else {
            LOG_USR("Non ci sono più piatti di %s!", stazioni[PRIMI].piatti[primi[k]]);
        }
    }

    free(primi);
    free(prior_primi);
}

int main(int argc, char *argv[]) {
    struct sigaction sa;

    sa.sa_handler = handle_signal;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    sigaction(SIG_END_SIM, &sa, NULL);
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

    srand(time(NULL) ^ getpid());
    shmem_get(argv[1], ID_SHMEM_STAZIONI, &shmem_stazioni);
    id_coda_primi = mqueue_get(argv[1], ID_MQUEUE_UTENTI_PRIMI);

    while(1) {
        pause();

        if(simulazione_terminata) {
            break;
        }

        if(fase == SIG_CLOSE) {
            LOG_USR("Sono sazio!");
            continue;
        }

        LOG_USR("Mi metto in coda alla stazione dei PRIMI!");
        //mqueue_send(id_coda_primi, )

        scegli_piatti();
    }

    LOG_USR("Addio");

    return EXIT_SUCCESS;
}
