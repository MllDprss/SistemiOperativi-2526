#include <time.h>

#include <utility.h>
#include <stazione_distribuzione.h>

#include <ipc/message_queue.h>
#include <ipc/semaphores.h>
#include <ipc/shared_memory.h>

Stazione stazioni[NUM_STAZIONI_DISTRIBUZIONE];
shmem_seg shmem_stazioni = {-1, (void *)-1, 0, -1};
shmem_seg shmem_sstatus = {-1, (void *)-1, 0, -1};

int id_coda_primi = -1;

volatile int stato_simulazione = -1;

void handle_signal(int sig) {
    (void)sig;

    shmem_read((void *)&stato_simulazione, 1, sizeof(int), &shmem_sstatus);
}

void termina_processo(void) {
    kill(getppid(), SIG_FIGLIO_INT);
    exit(EXIT_FAILURE);
}

void scegli_piatti(TipoStazione ts) {
    shmem_read(stazioni, NUM_STAZIONI_DISTRIBUZIONE, sizeof(Stazione), &shmem_stazioni);

    int *prior_primi = (int *)malloc(sizeof(int) * stazioni[ts].num_piatti);
    for(int k = 0; k < stazioni[ts].num_piatti; k++) {
        prior_primi[k] = rand();
    }

    int num_piatti = rand() % stazioni[ts].num_piatti + 1;

    LOG_USR("Ho scelto %d %s!", num_piatti, STAZIONE_TO_STR(ts));

    int *piatti = (int *)malloc(sizeof(int) * num_piatti);
    for(int k = 0; k < num_piatti; k++) {
        piatti[k] = rand() % stazioni[ts].num_piatti;

        LOG_USR("Ordino un piatto di %s!", stazioni[ts].piatti[piatti[k]]);

        if(stazioni[ts].quant[piatti[k]] > 0) {
            stazioni[ts].quant[piatti[k]]--;
            shmem_write(stazioni, 4, sizeof(Stazione), &shmem_stazioni);
            LOG_USR("Ho preso un piatto di %s!", stazioni[ts].piatti[piatti[k]]);
        } else {
            LOG_USR("Non ci sono più piatti di %s!", stazioni[ts].piatti[piatti[k]]);
        }
    }

    free(piatti);
    free(prior_primi);
}

int main(int argc, char *argv[]) {
    struct sigaction sa;

    sa.sa_handler = handle_signal;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    sigaction(SIG_EVENTO_MENSA, &sa, NULL);

    srand(time(NULL) ^ getpid());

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

    shmem_get(argv[1], ID_SHMEM_SSTATUS, &shmem_sstatus);

    LOG_USR("Utente inizializzato!");

    raise(SIGSTOP);

    shmem_get(argv[1], ID_SHMEM_STAZIONI, &shmem_stazioni);
    id_coda_primi = mqueue_get(argv[1], ID_MQUEUE_UTENTI_PRIMI);

    for(;;) {
        pause();

        if(stato_simulazione == SSTATUS_END_SIM) {
            break;
        }

        if(stato_simulazione == SSTATUS_END_DAY) {
            LOG_USR("Sono sazio!");
            continue;
        } else if(stato_simulazione == SSTATUS_OPEN) {
            LOG_USR("Mi metto in coda alla stazione dei PRIMI!");

            mqueue_send(id_coda_primi, MQUEUE_TYPE_STD_USER_ARRIVED, &(pid_t){getpid()}, sizeof(pid_t));
            raise(SIGSTOP);

            int tmp_sem = -1;
            mqueue_receive(id_coda_primi, getpid(), &tmp_sem, sizeof(int));

            scegli_piatti(PRIMI);

            sem_release(stazioni[PRIMI].id_sem_srvc_utenti, tmp_sem);
        }
    }

    sem_lock(id_sem_ctrl_utenti, 0);

    LOG_USR("Addio");

    return EXIT_SUCCESS;
}
