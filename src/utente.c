#define _GNU_SOURCE

#include <time.h>

#include <utility.h>
#include <stazione_distribuzione.h>

#include <ipc/message_queue.h>
#include <ipc/semaphores.h>
#include <ipc/shared_memory.h>

Stazione stazioni[NUM_STAZIONI_DISTRIBUZIONE];
shmem_seg shmem_stazioni = {-1, (void *)-1, 0, -1};
shmem_seg shmem_sstatus = {-1, (void *)-1, 0, -1}; // mettere read only questa memoria

int id_coda_primi = -1;

volatile int stato_simulazione = -1;

void handle_signal(int sig) {
    (void)sig; // Rimuove i warning di "variabile inutilizzata".

    shmem_read((void *)&stato_simulazione, 1, sizeof(int), &shmem_sstatus);
}

void termina_processo(void) {
    kill(getppid(), SIG_FIGLIO_INT);
    exit(EXIT_FAILURE);
}

void scegli_piatti(int *menu_scelto) {
    (void)menu_scelto;

    for(TipoStazione k = PRIMI; k < CASSA; k++) {
        int piatto_scelto = -1;
        char *nome_piatto = NULL;

        if(k == DESSERT) {
            int num = rand() % 2;

            if(num == 0) {
                piatto_scelto = rand() % stazioni[k].num_dolci;
                nome_piatto = stazioni[k].dolci[piatto_scelto];
            } else if(num == 1) {
                piatto_scelto = rand() % stazioni[k].num_caffe;
                nome_piatto = stazioni[k].caffe[piatto_scelto];
            }
        } else {
            piatto_scelto = rand() % stazioni[k].num_piatti;
            nome_piatto = stazioni[k].piatti[piatto_scelto];
        }

        LOG_USR("Scelgo un piatto di %s!", nome_piatto);
    }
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

    shmem_read(stazioni, NUM_STAZIONI_DISTRIBUZIONE, sizeof(Stazione), &shmem_stazioni);

    for(;;) {
        pause();

        if(stato_simulazione == SSTATUS_END_SIM) {
            break;
        }

        if(stato_simulazione == SSTATUS_END_DAY) {
            LOG_USR("Sono sazio!");
            continue;
        } else if(stato_simulazione == SSTATUS_OPEN) {
            scegli_piatti(NULL);

            LOG_USR("Mi metto in coda alla stazione dei PRIMI!");

            mqueue_send(id_coda_primi, MQUEUE_TYPE_STD_USER_ARRIVED, &(pid_t){getpid()}, sizeof(pid_t));
            //raise(SIGSTOP);

            int tmp_sem = -1;
            mqueue_receive(id_coda_primi, getpid(), &tmp_sem, sizeof(int));

            int tempo_servizio = genera_valore_intervallo(stazioni[PRIMI].tempo_medio_servizio, 50);

            struct timespec delay = {
                .tv_sec  = tempo_servizio / 1e9,
                .tv_nsec = tempo_servizio % (long)1e9
            };

            nanosleep(&delay, NULL);

            sem_release(stazioni[PRIMI].id_sem_srvc_utenti, tmp_sem);
        }
    }

    sem_lock(id_sem_ctrl_utenti, 0);

    LOG_USR("Sono stato terminato correttamente!");

    return EXIT_SUCCESS;
}
