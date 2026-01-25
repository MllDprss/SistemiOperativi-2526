#include <utility.h>
#include <stazione_distribuzione.h>

#include <ipc/message_queue.h>
#include <ipc/semaphores.h>
#include <ipc/shared_memory.h>

typedef struct MenuScelto {
    int primo, secondo, dolce, caffe;
} MenuScelto;

Stazione stazioni[NUM_STAZIONI_DISTRIBUZIONE];
shmem_seg shmem_stazioni = {-1, (void *)-1, 0, -1};
shmem_seg shmem_sstatus = {-1, (void *)-1, 0, -1};

int id_code_stazioni[NUM_STAZIONI_DISTRIBUZIONE];

int id_sem_ctrl_utenti = -1;

volatile int stato_simulazione = -1;
char *ftok_file_path = NULL;

void signal_handler(int sig) {
    (void)sig; // Rimuove i warning di "variabile inutilizzata".

    shmem_read((void *)&stato_simulazione, 1, sizeof(int), &shmem_sstatus);
}

void termina_processo(void) {
    kill(getppid(), SIG_FIGLIO_INT);
    exit(EXIT_FAILURE);
}

int load_ipc_resources(void) {
    if(shmem_get_ro(ftok_file_path, ID_SHMEM_SSTATUS, &shmem_sstatus) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile ottenere la memoria condivisa dello stato della simulazione!");
        return 0;
    }

    if(shmem_get_ro(ftok_file_path, ID_SHMEM_STAZIONI, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile ottenere la memoria condivisa delle stazioni!");
        return 0;
    }

    for(TipoStazione s = PRIMI; s <= CASSA; s++) {
        id_code_stazioni[s] = mqueue_get(ftok_file_path, GET_MQUEUE_UTENTI_FTOK_ID(s));
        if(id_code_stazioni[s] == -1) {
            LOG_ERROR("UTENTE", "Impossibile ottenere la coda utenti della stazione %s!", STAZIONE_TO_STR(s));
            return 0;
        }
    }

    return 1;
}

void scegli_piatti(MenuScelto *menu_scelto, TipoStazione stazione) {
    char *nome_piatto = NULL;

    // Primi
    if(stazione == NESSUNA || stazione == PRIMI) {
        menu_scelto->primo = rand() % stazioni[PRIMI].num_piatti;
        nome_piatto = stazioni[PRIMI].piatti[menu_scelto->primo];

        LOG_USR("Scelgo un PRIMO piatto di %s!", nome_piatto);
    }

    // Secondi
    if(stazione == NESSUNA || stazione == SECONDI) {
        menu_scelto->secondo = rand() % stazioni[SECONDI].num_piatti;
        nome_piatto = stazioni[SECONDI].piatti[menu_scelto->secondo];

        LOG_USR("Scelgo un SECONDO piatto di %s!", nome_piatto);
    }

    // Dessert
    if(stazione == NESSUNA || stazione == DESSERT) {
        if(rand() % 2 == 0) {
            menu_scelto->dolce = rand() % stazioni[DESSERT].num_dolci;
            menu_scelto->caffe = -1;
            nome_piatto = stazioni[DESSERT].dolci[menu_scelto->dolce];
        } else {
            menu_scelto->caffe = rand() % stazioni[DESSERT].num_caffe;
            menu_scelto->dolce = -1;
            nome_piatto = stazioni[DESSERT].caffe[menu_scelto->caffe];
        }

        LOG_USR("Scelgo un DESERT di %s!", nome_piatto);
    }
}

int main(int argc, char *argv[]) {
    handle_signal(SIG_EVENTO_MENSA, signal_handler);

    srand(time(NULL) ^ getpid());

    if(argc != ARG_COUNT_UTENTE) {
        LOG_ERROR("UTENTE", "Numero di argomenti errato! SINOSSI -> %s <file_chiave>", argv[0]);
        exit(EXIT_FAILURE);
    }

    ftok_file_path = argv[1];

    id_sem_ctrl_utenti = sem_get(ftok_file_path, ID_SEM_CTRL_UTENTI);
    if(id_sem_ctrl_utenti == -1) {
        LOG_ERROR("UTENTE", "Id del semaforo di controllo non valido!");
        exit(EXIT_FAILURE);
    }

    sem_lock(id_sem_ctrl_utenti, 0);
    LOG_USR("Utente inizializzato!");

    raise(SIGSTOP);

    if(!load_ipc_resources()) {
        termina_processo();
    }

    shmem_read(stazioni, NUM_STAZIONI_DISTRIBUZIONE, sizeof(Stazione), &shmem_stazioni);

    for(;;) {
        pause();

        if(stato_simulazione == SSTATUS_END_SIM) {
            break;
        }

        if(stato_simulazione == SSTATUS_END_DAY) {
            LOG_USR("Torno a casa!");
            continue;
        }

        if(stato_simulazione == SSTATUS_OPEN) {
            MenuScelto ms;
            scegli_piatti(&ms, ALL);

            TipoStazione s = PRIMI;
            while(s <= DESSERT) {
                UserRequest request = {.user_pid = getpid()};
                switch(s) {
                    case PRIMI:
                        request.filter = 0;
                        request.plate = ms.primo;
                        break;
                    case SECONDI:
                        request.filter = 0;
                        request.plate = ms.secondo;
                        break;
                    case DESSERT:
                        if(ms.dolce != -1) {
                            request.filter = 1;
                            request.plate = ms.dolce;
                        } else {
                            request.filter = 2;
                            request.plate = ms.caffe;
                        }
                        break;
                    default:
                        break;
                }

                mqueue_send(id_code_stazioni[s], MQUEUE_TYPE_STD_USER_ARRIVED, &request, sizeof(UserRequest));
                LOG_USR("Mi metto in coda alla stazione dei %s!", STAZIONE_TO_STR(s));

                OperatorResponse response;
                mqueue_receive(id_code_stazioni[s], getpid(), &response, sizeof(OperatorResponse));

                if(!response.available) {
                    // Non disponibile scegli altro
                    continue;
                } else {
                    sleep_ns(genera_valore_intervallo(stazioni[s].tempo_medio_servizio, 50));
                    sem_release(stazioni[s].id_sem_srvc_utenti, response.id_sem);
                }

                s++;
            }
        }
    }

    sem_lock(id_sem_ctrl_utenti, 0);

    LOG_USR("Sono stato terminato correttamente!");

    return EXIT_SUCCESS;
}
