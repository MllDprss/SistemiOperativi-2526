#define _GNU_SOURCE

#include <utility.h>
#include <stazione_distribuzione.h>

#include <ipc/message_queue.h>
#include <ipc/semaphores.h>
#include <ipc/shared_memory.h>

#include <array_list.h>

// --- GLOBALI ---
volatile int stato_simulazione = -1;

char *ftok_file_path = NULL;

Stazione stazioni[NUM_STAZIONI_DISTRIBUZIONE];

ArrayList *available_dishes[NUM_CATEGORIE_PIATTI] = {NULL, NULL, NULL};

AuxParams aux_pars;

int offset_write_raw = -1;

//Statistiche stat;

// --- RISORSE IPC ---
shmem_seg shmem_stazioni = EMPTY_SHMEM_SEG;
shmem_seg shmem_sstatus = EMPTY_SHMEM_SEG;
shmem_seg shmem_aux_par = EMPTY_SHMEM_SEG;
shmem_seg shmem_stat = EMPTY_SHMEM_SEG;
shmem_seg shmem_stato_usr = EMPTY_SHMEM_SEG;

int id_sem_ctrl_utenti = -1;
int id_sem_srvc_utenti[NUM_STAZIONI_DISTRIBUZIONE] = {-1, -1, -1, -1};
int id_sem_table_seats = -1;

int id_mqueue_utenti[NUM_STAZIONI_DISTRIBUZIONE] = {-1, -1, -1, -1};
int id_mqueue_utenti_pid[NUM_STAZIONI_DISTRIBUZIONE] = {-1, -1, -1, -1};
int id_mqueue_table_seats = -1;
int id_mqueue_table_seats_pid = -1;

// --- ENUM CODICI DI RITORNO ---
typedef enum {
    RET_SUCCESS = 0,    // Nessun errore
    RET_INTERR,         // Usata dalla funzione che aggiorna le statistiche per segnalare interruzione
    RET_RETRY_CATEGORY, // L'utente ha scelto un altro piatto della stessa categoria
    RET_SKIP_CATEGORY,  // L'utente non ha piu' trovato piatti della categoria
    RET_GIVE_UP,        // L'utente non ha trovato piatti delle categoria PRIMI e SECONDI, o mensa sta chiudendo
    RET_GENERIC_ERR     // Errore generico (non dovuto a stati previsti nella simulazione)
} retcode_t;

// --- FUNZIONI ---
void termina_processo(void) {
    kill(getppid(), SIG_FIGLIO_INT);
    exit(EXIT_FAILURE);
}

void signal_handler(int sig) {
    (void)sig; // Rimuove i warning di "variabile inutilizzata".

    // Qui verifico solo != SHM_SUCCESS in quanto non può verificarsi SHM_INT_ERR (causato da SIGUSR1 e 2)
    if(shmem_read((void *)&stato_simulazione, &shmem_sstatus) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile leggere dalla memoria condivisa dello stato della simulazione!");
        termina_processo();
    }
}

int load_ipc_resources(void) {
    // Qui verifico solo != SHM_SUCCESS in quanto non può verificarsi SHM_INT_ERR (causato da SIGUSR1 e 2)

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        id_mqueue_utenti[s] = mqueue_get(ftok_file_path, GET_MQUEUE_UTENTI_FTOK_ID(s));
        if(id_mqueue_utenti[s] == -1) {
            LOG_ERROR("UTENTE", "Impossibile ottenere la coda servizio utenti della stazione %s!", STAZIONE_TO_STR(s));
            return 0;
        }

        id_mqueue_utenti_pid[s] = mqueue_get(ftok_file_path, GET_MQUEUE_UTENTI_PID_FTOK_ID(s));
        if(id_mqueue_utenti_pid[s] == -1) {
            LOG_ERROR("UTENTE", "Impossibile ottenere la coda servizio utenti della stazione %s (PID)!", STAZIONE_TO_STR(s));
            return 0;
        }

        id_sem_srvc_utenti[s] = sem_get(ftok_file_path, GET_SEM_SRVC_UTENTI_FTOK_ID(s));
        if(id_sem_srvc_utenti[s] == -1) {
            LOG_ERROR("UTENTE", "Impossibile ottenere il semaforo servizio utenti stazione %s!", STAZIONE_TO_STR(s));
            return 0;
        }
    }

    id_mqueue_table_seats = mqueue_get(ftok_file_path, ID_MQUEUE_TABLE_SEATS);
    if(id_mqueue_table_seats == -1) {
        LOG_ERROR("UTENTE", "Impossibile ottenere la coda dei tavoli!");
        return 0;
    }

    id_mqueue_table_seats_pid = mqueue_get(ftok_file_path, ID_MQUEUE_TABLE_SEATS_PID);
    if(id_mqueue_table_seats_pid == -1) {
        LOG_ERROR("UTENTE", "Impossibile ottenere la coda dei tavoli (PID)!");
        return 0;
    }

    id_sem_table_seats = sem_get(ftok_file_path, ID_SEM_TABLE_SEATS);
    if(id_sem_table_seats == -1) {
        LOG_ERROR("UTENTE", "Impossibile ottenere il semaforo di controllo dei tavoli!");
        return 0;
    }

    if(shmem_get_ro(ftok_file_path, ID_SHMEM_SSTATUS, &shmem_sstatus) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile ottenere la memoria condivisa dello stato della simulazione!");
        return 0;
    }

    if(shmem_get_ro(ftok_file_path, ID_SHMEM_STAZIONI, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile ottenere la memoria condivisa delle stazioni!");
        return 0;
    }
    if(shmem_read(stazioni, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile leggere dalla memoria condivisa delle stazioni!");
        return 0;
    }

    if(shmem_get_ro(ftok_file_path, ID_SHMEM_AUX_PAR, &shmem_aux_par) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile ottenere la memoria condivisa dei parametri ausiliari!");
        return 0;
    }
    if(shmem_read(&aux_pars, &shmem_aux_par) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile leggere dalla memoria condivisa dei parametri ausiliari!");
        return 0;
    }

    // if(shmem_get(ftok_file_path, ID_SHMEM_STAT, &shmem_stat) != SHM_SUCCESS) {
    //     LOG_ERROR("UTENTE", "Impossibile ottenere la memoria delle statistiche!");
    //     return 0;
    // }

    shmem_get(ftok_file_path, ID_SHMEM_STATO_USR, &shmem_stato_usr);

    return 1;
}

void free_all_resources(void) {
    arraylist_free(&available_dishes[TS_PRIMI]);
    arraylist_free(&available_dishes[TS_SECONDI]);
}

void scegli_piatti(int menu_scelto[], TipoStazione filtro) {
    char log_output[LOG_BUF_SIZE];

    if(filtro == TS_NESSUNA) {
        for(int k = 0; k < NUM_CATEGORIE_PIATTI; k++) {
            menu_scelto[k] = CODICE_PIATTO_SCELTO;
        }

        // Probabilita' che prenda un dolce/caffe'
        if(!GENERA_PROBABILITA(PROB_PRENDI_CAFFE)) {
            menu_scelto[TS_CAFFE] = CODICE_PIATTO_NON_SCELTO;
        }

        snprintf(log_output, LOG_BUF_SIZE, "Menu' scelto --> - ");
    } else {
        snprintf(log_output, LOG_BUF_SIZE, "Cambio --> - ");
    }

    for(TipoStazione s = TS_PRIMI; s <= TS_CAFFE; s++) {
        // Salto le categorie che l'utente non ha voluto prendere
        if(menu_scelto[s] == CODICE_PIATTO_NON_SCELTO) {
            continue;
        }

        // Prima inizializzazione di array list
        if(!available_dishes[s]) {
            available_dishes[s] = arraylist_create(stazioni[s].num_piatti);
        }

        // Scelta del menu' intero (costruzione lista disponibilita')
        if(filtro == TS_NESSUNA) {
            arraylist_build(available_dishes[s], stazioni[s].num_piatti);
        }

        // Scelta del menu (scelta casuale in base alle disponibilita')
        if(filtro == TS_NESSUNA || filtro == s) {
            if(arraylist_length(available_dishes[s]) == 0) {
                menu_scelto[s] = CODICE_CATEGORIA_FINITA;
            } else {
                arraylist_random_choice(available_dishes[s], &menu_scelto[s]);
                arraylist_remove(available_dishes[s], menu_scelto[s]);
            }
        }

        // Costruzione del menu per la stampa (esclusione piatti categoria finita)
        if(menu_scelto[s] != CODICE_CATEGORIA_FINITA) {
            strconcat(log_output, stazioni[s].piatti[menu_scelto[s]], LOG_BUF_SIZE);
            strconcat(log_output, " - ", LOG_BUF_SIZE);
        }
    }

    LOG_USR("%s", log_output);
}

int send_request(UORequest *request, int menu_scelto[], TipoStazione stazione) {
    // Costruzione richiesta
    request->user_pid = getpid();

    if(stazione == TS_CASSA) {
        for(int k = 0; k < NUM_CATEGORIE_PIATTI; k++) {
            if(menu_scelto[k] != CODICE_PIATTO_NON_SCELTO && menu_scelto[k] != CODICE_CATEGORIA_FINITA) {
                request->categorie_scelte[k] = 1;
            } else {
                request->categorie_scelte[k] = 0;
            }
        }
    } else {
        request->piatto = menu_scelto[stazione];
    }

    clock_gettime(CLOCK_REALTIME, &request->tempo_arrivo);

    LOG_USR("Mi metto in coda alla stazione %s!", STAZIONE_TO_STR(stazione));

    // Invio richiesta
    if(mqueue_send(id_mqueue_utenti[stazione], MQUEUE_TYPE_UTENTE_ATTESA_STAZIONE, request, sizeof(UORequest)) != MQUEUE_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile inviare la richiesta nella coda messaggi della stazione %s!", STAZIONE_TO_STR(stazione));
        return 0;
    }

    return 1;
}

// retcode_t aggiorna_statistiche(int *field, int step) {
//     retcode_t retcode = RET_SUCCESS;

//     shmerr_t shmerr;
//     do {
//         shmerr = shmem_read_lock(&stat, 1, sizeof(Statistiche), &shmem_stat);

//         switch(shmerr) {
//             case SHM_SUCCESS:
//                 break;
//             case SHM_SEM_INT_ERR:
//                 retcode = RET_INTERR;
//                 if(step == -1) LOG_ERROR("DEBUG", "Richiedo nuovamente accesso alle statistiche!");
//                 break;
//             default:
//                 LOG_ERROR("UTENTE", "Impossibile leggere le statistiche!");
//                 return RET_GENERIC_ERR;
//         }
//     } while(shmerr == SHM_SEM_INT_ERR);

//     (*field) += step;

//     if(shmem_write_release(&stat, 1, sizeof(Statistiche), &shmem_stat) != SHM_SUCCESS) {
//         LOG_ERROR("UTENTE", "Impossibile scrivere le statistiche!");
//         return RET_GENERIC_ERR;
//     }

//     return retcode;
// }

retcode_t receive_response(UOResponse *response, int menu_scelto[], TipoStazione stazione) {
    // Qui verifico sia MQUEUE_GENERIC_ERR sia MQUEUE_INT_ERR (causato da SIGUSR1, interrompe la receive)

    shmem_write_raw(1, offset_write_raw, &shmem_stato_usr);

    switch(mqueue_receive(id_mqueue_utenti_pid[stazione], getpid(), response, sizeof(UOResponse))) {
        case MQUEUE_SUCCESS:
            break;
        case MQUEUE_INT_ERR:
            LOG_USR("La mensa sta chiudendo e non sono stato servito!");
            return RET_GIVE_UP;
        default:
            LOG_ERROR("UTENTE", "Impossibile ricevere risposta dalla coda messaggi della stazione %s (PID)!", STAZIONE_TO_STR(stazione));
            return RET_GENERIC_ERR;
    }

    shmem_write_raw(0, offset_write_raw, &shmem_stato_usr);

    if(stazione != TS_CASSA && !response->available) {
        LOG_USR("Il piatto '%s' non e' disponibile, scelgo altro!", stazioni[stazione].piatti[menu_scelto[stazione]]);

        scegli_piatti(menu_scelto, stazione);

        if(menu_scelto[stazione] == CODICE_CATEGORIA_FINITA) {
            LOG_USR("Non ci sono piu' %s disponibili, rinuncio al piatto!", STAZIONE_TO_STR(stazione));

            // Condizione per lasciare la mensa se non ha trovato certi piatti
            if(stazione == TS_SECONDI && menu_scelto[TS_PRIMI] == CODICE_CATEGORIA_FINITA) {
                LOG_USR("Non ho potuto prendere nessun PRIMO e nessun SECONDO!");
                return RET_GIVE_UP;
            }

            return RET_SKIP_CATEGORY;
        }

        return RET_RETRY_CATEGORY;
    }

    // Sleep (simulazione dell'esecuzione dell'operazione)
    uint64_t tsleep = (uint64_t)genera_valore_intervallo(stazioni[stazione].tempo_medio_servizio, GET_PERCENT_AVG_SRVC(stazione)) * aux_pars.n_nano_secs / 60ULL;
    sleep_ns(tsleep);

    // Libero il semaforo servizio utenti per liberare l'operatore
    if(sem_release(id_sem_srvc_utenti[stazione], response->sem_idx) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile rilasciare il semaforo servizio utenti stazione %s!", STAZIONE_TO_STR(stazione));
        return RET_GENERIC_ERR;
    }

    if(stazione == TS_CASSA) {
        LOG_USR("Ho pagato $ %.2f!", response->price);
    } else {
        LOG_USR("Ho preso il piatto '%s'!", stazioni[stazione].piatti[menu_scelto[stazione]]);
    }

    return RET_SUCCESS;
}

int consuma_pasto(int posto) {
    uint64_t min_consumazione = (uint64_t)genera_valore_intervallo(NUM_MIN_CONSUMAZIONE_PASTO, PERCENT_CONSUMAZIONE_PASTO) * aux_pars.n_nano_secs;
    sleep_ns(min_consumazione);

    LOG_USR("Ho finito di mangiare, lascio il tavolo %d!", posto + 1);

    pid_t utente_in_attesa;
    switch(mqueue_receive_nowait(id_mqueue_table_seats, MQUEUE_TYPE_UTENTE_ATTESA_TAVOLI, &utente_in_attesa, sizeof(pid_t))) {
        case MQUEUE_SUCCESS:
            if(mqueue_send(id_mqueue_table_seats_pid, utente_in_attesa, &posto, sizeof(int)) != MQUEUE_SUCCESS) {
                LOG_ERROR("UTENTE", "Impossibile inviare messaggi nella coda dei tavoli (PID)!");
                return 0;
            }
            break;
        case MQUEUE_NO_MSG_ERR:
            break;
        default:
            LOG_ERROR("UTENTE", "Impossibile ricevere messaggi dalla coda dei tavoli!");
            return 0;
    }

    // Lascia libero il posto
    if(sem_release(id_sem_table_seats, posto) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile rilasciare il posto a tavola!");
        return 0;
    }

    return 1;
}

retcode_t trova_posto_tavola(void) {
    LOG_USR("Cerco un posto a tavola!");

    int posto = 0;
    while(posto < aux_pars.nof_table_seats) {
        switch(sem_lock_nowait(id_sem_table_seats, posto)) {
            case SEM_SUCCESS:
                LOG_USR("Ho trovato il posto %d a tavola!", posto + 1);
                return consuma_pasto(posto) ? RET_SUCCESS : RET_GENERIC_ERR;
            case SEM_ZERO_VAL_ERR:
                break;
            default:
                LOG_ERROR("UTENTE", "Impossibile bloccare il semaforo dei tavoli!");
                return RET_GENERIC_ERR;
        }

        posto++;
    }

    LOG_USR("Non ci sono posti liberi, attendo!");

    if(mqueue_send(id_mqueue_table_seats, MQUEUE_TYPE_UTENTE_ATTESA_TAVOLI, &(pid_t){getpid()}, sizeof(pid_t)) != MQUEUE_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile inviare messaggio nella coda dei tavoli!");
        return RET_GENERIC_ERR;
    }

    shmem_write_raw(1, offset_write_raw, &shmem_stato_usr);

    switch(mqueue_receive(id_mqueue_table_seats_pid, getpid(), &posto, sizeof(int))) {
        case MQUEUE_SUCCESS:
            break;
        case MQUEUE_INT_ERR:
            LOG_USR("La mensa sta chiudendo e non sono riuscito a consumare il pasto!");
            return RET_GIVE_UP;
        default:
            LOG_ERROR("UTENTE", "Impossibile ricevere messaggi dalla coda dei tavoli (PID)!");
            return RET_GENERIC_ERR;
    }

    shmem_write_raw(0, offset_write_raw, &shmem_stato_usr);

    LOG_USR("Si e' liberato il posto %d a tavola!", posto + 1);

    if(sem_lock(id_sem_table_seats, posto) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile bloccare il semaforo di controllo dei tavoli!");
        return RET_GENERIC_ERR;
    }

    return consuma_pasto(posto) ? RET_SUCCESS : RET_GENERIC_ERR;
}

int main(int argc, char *argv[]) {
    atexit(free_all_resources);

    handle_signal(SIG_EVENTO_MENSA, signal_handler);

    srand(time(NULL) ^ getpid());

    if(argc != ARG_COUNT_UTENTE) {
        LOG_ERROR("UTENTE", "Numero di argomenti errato! SINOSSI -> %s <file_chiave>", argv[0]);
        exit(EXIT_FAILURE);
    }

    ftok_file_path = argv[1];

    string_to_int(argv[2], &offset_write_raw);

    id_sem_ctrl_utenti = sem_get(ftok_file_path, ID_SEM_CTRL_UTENTI);
    if(id_sem_ctrl_utenti == -1) {
        LOG_ERROR("UTENTE", "Id del semaforo di controllo non valido!");
        exit(EXIT_FAILURE);
    }

    if(sem_lock(id_sem_ctrl_utenti, 0) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile bloccare il semaforo controllo utenti!");
        exit(EXIT_FAILURE);
    }

    LOG_USR("Utente inizializzato!");
    raise(SIGSTOP);

    if(!load_ipc_resources()) {
        termina_processo();
    }

    do {
        pause();

        if(stato_simulazione == SSTATUS_START_DAY) {
            continue;
        }

        if(stato_simulazione == SSTATUS_OPEN) {
            LOG_USR("Entro nella mensa!");

            UORequest request;
            UOResponse response;
            int menu_scelto[NUM_CATEGORIE_PIATTI];

            scegli_piatti(menu_scelto, TS_NESSUNA);

            int servito = 1;
            TipoStazione stazione = TS_PRIMI;
            while(stazione <= TS_CASSA && stato_simulazione == SSTATUS_OPEN) {
                // L'utente ha deciso di non prendere il piatto della categoria
                if(stazione != TS_CASSA && menu_scelto[stazione] == CODICE_PIATTO_NON_SCELTO) {
                    stazione++;
                    continue;
                }

                if(!send_request(&request, menu_scelto, stazione)) {
                    termina_processo();
                }

                switch(receive_response(&response, menu_scelto, stazione)) {
                    case RET_SUCCESS:
                        break;
                    case RET_GIVE_UP:
                        servito = 0;
                        stazione = TS_NESSUNA;
                        continue;
                    case RET_SKIP_CATEGORY:
                        stazione++;
                        continue;
                    case RET_RETRY_CATEGORY:
                        continue;
                    default:
                        termina_processo();
                }

                stazione++;
            }

            if(!servito) {
                // Aggiorno le statistiche dei non serviti
                // if(!aggiorna_statistiche(&stat.num_utenti_non_serviti_day)) {
                //     termina_processo();
                // }
                continue;
            }

            if(stato_simulazione != SSTATUS_OPEN) {
                LOG_USR("La mensa sta chiudendo e non sono arrivato ai tavoli!");
                continue;
            }

            switch(trova_posto_tavola()) {
                case RET_SUCCESS:
                    break;
                case RET_GIVE_UP:
                    // Aggiorno le statistiche di quelli che rinunciano
                    // if(!aggiorna_statistiche(&stat.num_utenti_rinuncia_day)) {
                    //     termina_processo();
                    // }
                    break;
                default:
                    termina_processo();
            }

            // Aggiorno le statistiche dei serviti
            // if(!aggiorna_statistiche(&stat.num_utenti_serviti_day)) {
            //     termina_processo();
            // }
        }

        if(stato_simulazione == SSTATUS_CLOSE) {
            //LOG_USR("Torno a casa!");
            continue;
        }

        if(stato_simulazione == SSTATUS_END_DAY) {
            continue;
        }
    } while(stato_simulazione != SSTATUS_END_SIM);

    if(sem_lock(id_sem_ctrl_utenti, 0) != SEM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile bloccare il semaforo controllo utenti!");
        exit(EXIT_FAILURE);
    }

    //LOG_USR("Sono stato terminato correttamente!");

    return EXIT_SUCCESS;
}
