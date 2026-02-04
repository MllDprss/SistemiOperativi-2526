#define _GNU_SOURCE

#include <utility.h>
#include <stazione_distribuzione.h>

#include <ipc/message_queue.h>
#include <ipc/semaphores.h>
#include <ipc/shared_memory.h>

// --- GLOBALI ---
char *ftok_file_path = NULL;

Stazione stazioni[NUM_STAZIONI_DISTRIBUZIONE];

TipoStazione stazione_assegnata = TS_NESSUNA;

int posto_assegnato = -1;

int count_pause = 0;

AuxParams par_aux;

Statistiche stat;

// --- RISORSE IPC ---
// Segmenti di memoria condivisa
shmem_seg shmem_statistiche = EMPTY_SHMEM_SEG;
shmem_seg shmem_stazioni    = EMPTY_SHMEM_SEG;
shmem_seg shmem_par_aux     = EMPTY_SHMEM_SEG;
shmem_seg shmem_sim_status  = EMPTY_SHMEM_SEG;

// Id dei semafori
int id_sem_ctrl_operatori  = -1;
int id_sem_seats_operatori = -1;
int id_sem_srvc_utenti     = -1;

// Id delle code messaggi
int id_mqueue_utenti     = -1;
int id_mqueue_operatori  = -1;

// --- ENUM CODICI DI RITORNO ---
typedef enum {
    RET_SUCCESS = 0,    // Nessun errore
    RET_NO_PAUSE,       // L'operatore non va in pausa (non puo' o non vuole)
    RET_INTERR,         // L'operatore e' in coda per lavorare e la mensa sta chiudendo
    RET_GENERIC_ERR     // Errore generico (non dovuto a stati previsti nella simulazione)
} retcode_t;

// --- FUNZIONI ---
void termina_processo(void) {
    kill(getppid(), SIG_FIGLIO_TERMINATO);
    exit(EXIT_FAILURE);
}

int load_ipc_resources(void) {
    shmem_get(ftok_file_path, KEY_SHMEM_STATISTICHE, &shmem_statistiche);

    shmem_get(ftok_file_path, KEY_SHMEM_STAZIONI, &shmem_stazioni);
    shmem_read(stazioni, &shmem_stazioni);

    shmem_get_ro(ftok_file_path, KEY_SHMEM_PARAMETRI_AUSILIARI, &shmem_par_aux);
    shmem_read(&par_aux, &shmem_par_aux);

    shmem_get_ro(ftok_file_path, KEY_SHMEM_SIM_STATUS, &shmem_sim_status);

    id_sem_ctrl_operatori = sem_get(ftok_file_path, KEY_SEM_CTRL_OPERATORI);
    id_sem_seats_operatori = sem_get(ftok_file_path, GET_SEM_SEATS_OPERATORI_KEY(stazione_assegnata));
    id_sem_srvc_utenti = sem_get(ftok_file_path, GET_SEM_SRVC_UTENTI_KEY(stazione_assegnata));

    id_mqueue_utenti = mqueue_get(ftok_file_path, GET_MQUEUE_UTENTI_KEY(stazione_assegnata));
    id_mqueue_operatori = mqueue_get(ftok_file_path, GET_MQUEUE_OPERATORI_KEY(stazione_assegnata));

    return 1;
}

// int aggiorna_statistiche(int *field) {
//     if(shmem_read_lock(&stat, 1, sizeof(Statistiche), &shmem_stat) != SHM_SUCCESS) {
//         LOG_ERROR("UTENTE", "Impossibile leggere le statistiche!");
//         return 0;
//     }

//     (*field)++;
    
//     if(shmem_write_release(&stat, 1, sizeof(Statistiche), &shmem_stat) != SHM_SUCCESS) {
//         LOG_ERROR("UTENTE", "Impossibile scrivere le statistiche!");
//         return 0;
//     }

//     return 1;
// }

int cerca_posto_lavoro(void) {
    posto_assegnato = -1;

    LOG_OPR("Cerco un posto disponibile nella stazione %s!", STAZIONE_TO_STR(stazione_assegnata));

    for(int i = 0; i < stazioni[stazione_assegnata].posti_lavoro_totali && posto_assegnato == -1; i++) {
        if(sem_lock_nowait(id_sem_seats_operatori, i) == SEM_SUCCESS) {
            posto_assegnato = i;
        }
    }

    if(posto_assegnato != -1) {
        LOG_OPR("Ho preso posizione alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
    } else {
        LOG_OPR("Tutte le postazioni alla stazione %s sono occupate, mi metto in attesa!", STAZIONE_TO_STR(stazione_assegnata));
    }

    return 1;
}

retcode_t decisione_pausa(void) {
    if(count_pause >= par_aux.nof_pause) {
        LOG_OPR("Ho gia' fatto %d pause oggi, non ne posso fare altre!", count_pause);
        return RET_NO_PAUSE;
    }

    if(!GENERA_PROBABILITA(PROB_VA_IN_PAUSA)) {
        return RET_NO_PAUSE;
    }

    // Controllo se ci sono OPERATORI in attesa
    pid_t operatore_in_attesa;
    long received_type;

    if(mqueue_receive_nowait(id_mqueue_operatori, -MQUEUE_PROT_PROCESSO_IN_ATTESA, &operatore_in_attesa, sizeof(pid_t), &received_type) == MQUEUE_SUCCESS) {
        if(received_type == MQUEUE_PROT_TERMINA_RICEZIONE) {
            return RET_NO_PAUSE;
        } else {
            mqueue_send(id_mqueue_operatori, operatore_in_attesa, &posto_assegnato, sizeof(int));
        }
    } else {
        // Non ci sono OPERATORI in attesa (controllo le altre postazioni di lavoro)
        int operatori_attivi = 0;

        for(int i = 0; i < stazioni[stazione_assegnata].posti_lavoro_totali; i++) {
            switch(sem_lock_nowait(id_sem_seats_operatori, i)) {
                case SEM_SUCCESS:
                    // Posto vuoto -> Rilascia immediatamente il semaforo
                    if(sem_release(id_sem_seats_operatori, i) != SEM_SUCCESS) {
                        LOG_ERROR("OPERATORE", "Impossibile rilasciare il semaforo delle postazioni di lavoro della stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
                        return RET_GENERIC_ERR;
                    }
                    break;
                case SEM_ZERO_VAL_ERR:
                    // Non riesce a fare la lock -> la postazione e' occupata
                    operatori_attivi++;
                    break;
                default:
                    LOG_ERROR("OPERATORE", "Impossibile bloccare il semaforo delle postazioni di lavoro della stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
                    return RET_GENERIC_ERR;
            }
        }

        if(operatori_attivi <= 1) {
            LOG_OPR("Non posso andare in pausa perche' ci sono solo io alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
            return RET_NO_PAUSE;
        }
    }

    count_pause++;

    LOG_OPR("Vado in pausa dalla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));

    sem_release(id_sem_seats_operatori, posto_assegnato);
    posto_assegnato = -1;

    uint64_t tempo_pausa = (uint64_t)genera_valore_intervallo(NUM_MIN_PERIODO_PAUSA, PERCENT_PERIODO_PAUSA) * par_aux.n_nano_secs;
    sleep_ns(tempo_pausa);

    return RET_SUCCESS;
}

retcode_t process_request(void) {
    UORequest request;
    UOResponse response;
    long received_type;

    mqueue_receive(id_mqueue_utenti, -MQUEUE_PROT_PROCESSO_IN_ATTESA, &request, sizeof(UORequest), &received_type);

    if(received_type == MQUEUE_PROT_TERMINA_RICEZIONE) {
        LOG_OPR("La mensa sta chiudendo, lascio la postazione di lavoro!");
        return RET_INTERR;
    }

    if(stazione_assegnata == TS_CASSA) {
        if(received_type == MQUEUE_PROT_COMM_DISORDER) {
            LOG_COMM_DIS("Interruzione servizio della stazione CASSA per %d secondi!", request.piatto);

            sleep_ns((uint64_t)request.piatto * par_aux.n_nano_secs / 60ULL);

            return RET_SUCCESS;
        }

        LOG_OPR("Si e' presentato l'utente %d alla %s!", request.user_pid, STAZIONE_TO_STR(stazione_assegnata));
    } else {
        LOG_OPR(
            "Si e' presentato l'utente %d alla stazione %s, il quale ha ordinato '%s'!",
            request.user_pid,
            STAZIONE_TO_STR(stazione_assegnata),
            stazioni[stazione_assegnata].piatti[request.piatto]
        );
    }

    if(shmem_read_lock(stazioni, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile leggere dal segmento di memoria delle stazioni!");
        return RET_GENERIC_ERR;
    }

    if(stazione_assegnata == TS_CASSA) {
        response.sem_idx = posto_assegnato;

        response.price = 0;
        for(int i = 0; i < NUM_CATEGORIE_PIATTI; i++) {
            response.price += request.categorie_scelte[i] * stazioni[stazione_assegnata].prezzi[i];
        }

        stazioni[TS_CASSA].ricavo_totale += response.price;
    } else {
        int *quant = &stazioni[stazione_assegnata].quant[request.piatto];

        if(*quant == QT_INFINITA_PIATTI || *quant > 0) {
            response.sem_idx = posto_assegnato;
            response.available = 1;

            if(*quant > 0) {
                (*quant)--;
            }
        } else {
            response.sem_idx = -1;
            response.available = 0;
        }
    }

    if(shmem_write_release(stazioni, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile scrivere nel segmento di memoria delle stazioni!");
        return RET_GENERIC_ERR;
    }

    mqueue_send(id_mqueue_utenti, request.user_pid, &response, sizeof(UOResponse));

    if(stazione_assegnata == TS_CASSA || response.available) {
        switch(sem_lock(id_sem_srvc_utenti, posto_assegnato)) {
            case SEM_SUCCESS:
                break;
            case SEM_INT_ERR:
                LOG_OPR("La mensa sta chiudendo e non posso servire il cliente %d!", request.user_pid);
                return RET_SUCCESS;
            default:
                LOG_ERROR("OPERATORE", "Impossibile bloccare il semaforo servizio utenti stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
                return RET_GENERIC_ERR;
        }
    }

    LOG_OPR("L'utente %d ha lasciato la stazione %s!", request.user_pid, STAZIONE_TO_STR(stazione_assegnata));

    return RET_SUCCESS;
}

// int aggiorna_statistiche_servizio(double price, const UserRequest *request) {
//     if(shmem_read_lock(&stat, 1, sizeof(Statistiche), &shmem_stat) != SHM_SUCCESS) {
//         LOG_ERROR("UTENTE", "Impossibile leggere le statistiche!");
//         return 0;
//     }

//     // Aggiorna statistiche: incasso
//     stat.incasso_day += price;
//     stat.incasso_tot += price;
    
//     // Aggiorna tempo di attesa alla cassa
//     struct timespec now;
//     clock_gettime(CLOCK_REALTIME, &now);
//     double tempo_reale_sec = (now.tv_sec - request->tempo_arrivo.tv_sec) + (now.tv_nsec - request->tempo_arrivo.tv_nsec) / 1e9;
//     // Conversione tempo reale in minuti simulati
//     double tempo_attesa = (tempo_reale_sec / (aux_pars.n_nano_secs / 1e9)) * 60.0;

//     stat.tempo_attesa_cassa_totale += tempo_attesa;
//     stat.tempo_attesa_cassa_day += tempo_attesa;
//     stat.tempo_attesa_totale += tempo_attesa;
//     stat.tempo_attesa_day += tempo_attesa;
//     stat.num_servizi_cassa_tot++;
//     stat.num_servizi_cassa_day++;

//     if(shmem_write_release(&stat, 1, sizeof(Statistiche), &shmem_stat) != SHM_SUCCESS) {
//         LOG_ERROR("UTENTE", "Impossibile scrivere le statistiche!");
//         return 0;
//     }

//     return 1;
// }

int main(int argc, char *argv[]) {
    srand(time(NULL) ^ getpid());

    if(argc != ARG_COUNT_OPERATORE) {
        LOG_ERROR("OPERATORE", "Numero di argomenti errato! SINOSSI: %s <file_chiave> <stazione>", argv[0]);
        exit(EXIT_FAILURE);
    }

    ftok_file_path = argv[1];

    if(!string_to_int(argv[2], (int *)&stazione_assegnata)) {
        LOG_ERROR("OPERATORE", "Codice della stazione assegnata non valido!");
        exit(EXIT_FAILURE);
    }

    if(!load_ipc_resources()) {
        termina_processo();
    }

    if(sem_lock(id_sem_ctrl_operatori, 0) != SEM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile decrementare il semaforo controllo OPERATORI!");
        exit(EXIT_FAILURE);
    }

    LOG_OPR("Sono stato correttamente assegnato alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
    raise(SIGSTOP);

    for(;;) {
        int stato_simulazione;

        sem_lock(id_sem_ctrl_operatori, 0);
        shmem_read(&stato_simulazione, &shmem_sim_status);

        if(stato_simulazione == SIM_STATUS_END_SIM) {
            break;
        }

        if(stato_simulazione == SIM_STATUS_END_DAY) {
            if(posto_assegnato != -1) {
                sem_release(id_sem_seats_operatori, posto_assegnato);
            }
            continue;
        }

        if(stato_simulazione == SIM_STATUS_CLOSE) {
            continue;
        }

        if(stato_simulazione == SIM_STATUS_START_DAY) {
            if(!cerca_posto_lavoro()) {
                termina_processo();
            }
            continue;
        }

        while(stato_simulazione == SIM_STATUS_OPEN) {
            // Controllo di sicurezza sul cambiamento dello stato della simulazione
            shmem_read(&stato_simulazione, &shmem_sim_status);
            
            if(stato_simulazione != SIM_STATUS_OPEN) break;
            
            if(posto_assegnato == -1) {
                cerca_posto_lavoro();

                if(posto_assegnato == -1) {
                    mqueue_send(id_mqueue_operatori, MQUEUE_PROT_PROCESSO_IN_ATTESA, &(pid_t){getpid()}, sizeof(pid_t));
                    mqueue_receive(id_mqueue_operatori, getpid(), &posto_assegnato, sizeof(int), NULL);

                    if(posto_assegnato == CODICE_TERMINA_ATTESA_IN_CODA) {
                        LOG_OPR("Ero in attesa che si liberasse un posto ma la mensa e' stata chiusa!");
                        continue;
                    }

                    LOG_OPR("Si e' liberato un posto alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));

                    sem_lock(id_sem_seats_operatori, posto_assegnato);
                }
            }

            switch(process_request()) {
                case RET_SUCCESS:
                    break;
                case RET_INTERR:
                    continue;
                default:
                    termina_processo();
            }

            switch(decisione_pausa()) {
                case RET_SUCCESS:
                    break;
                case RET_NO_PAUSE:
                    break;
                default:
                    termina_processo();
            }
        }
    }

    if(sem_lock(id_sem_ctrl_operatori, 0) != SEM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile decrementare il semaforo controllo OPERATORI!");
        exit(EXIT_FAILURE);
    }

    LOG_OPR("Sono stato terminato correttamente!");

    return EXIT_SUCCESS;
}
