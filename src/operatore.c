#define _GNU_SOURCE

#include <utility.h>
#include <stazione_distribuzione.h>

#include <ipc/message_queue.h>
#include <ipc/semaphores.h>
#include <ipc/shared_memory.h>

// --- GLOBALI ---
volatile int stato_simulazione = -1;

char *ftok_file_path = NULL;

Stazione stazioni[NUM_STAZIONI_DISTRIBUZIONE];

TipoStazione stazione_assegnata = TS_NESSUNA;

int posto_assegnato = -1;

int operatore_contato = 0;

//int count_pause = 0;

Statistiche stat;

// --- RISORSE IPC ---
shmem_seg shmem_stazioni = {-1, (void *)-1, 0, -1};
shmem_seg shmem_sstatus = {-1, (void *)-1, 0, -1};
shmem_seg shmem_stat = {-1, (void *)-1, 0, -1};
shmem_seg shmem_aux_par = {-1, (void *)-1, 0, -1};

AuxParams aux_pars;

int id_mqueue_utenti = -1;
int id_mqueue_operatori = -1;

int id_sem_ctrl_operatori = -1;
int id_sem_srvc_utenti = -1;
int id_sem_seats_operatori = -1;

// --- ENUM CODICI DI RITORNO ---
typedef enum {
    RET_SUCCESS = 0,    // Nessun errore
    RET_EMPTY_QUEUE,    // Non ci sono piu' utenti in coda alla stazione
    RET_NO_PAUSE,       // L'operatore non va in pausa (non puo' o non vuole)
    RET_GENERIC_ERR     // Errore generico (non dovuto a stati previsti nella simulazione)
} retcode_t;

// --- FUNZIONI ---
void termina_processo(void) {
    kill(getppid(), SIG_FIGLIO_INT);
    exit(EXIT_FAILURE);
}

void signal_handler(int sig) {
    (void)sig;

    if(shmem_read((void *)&stato_simulazione, 1, sizeof(int), &shmem_sstatus) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile leggere dalla memoria condivisa dello stato della simulazione!");
        termina_processo();
    }
}

int load_ipc_resources(void) {
    id_mqueue_utenti = mqueue_get(ftok_file_path, GET_MQUEUE_UTENTI_FTOK_ID(stazione_assegnata));
    if(id_mqueue_utenti == -1) {
        LOG_ERROR("OPERATORE", "Impossibile ottenere la coda degli UTENTI della stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
        return 0;
    }

    id_mqueue_operatori = mqueue_get(ftok_file_path, GET_MQUEUE_OPERATORI_FTOK_ID(stazione_assegnata));
    if(id_mqueue_operatori == -1) {
        LOG_ERROR("OPERATORE", "Impossibile ottenere la coda degli OPERATORI della stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
        return 0;
    }

    id_sem_srvc_utenti = sem_get(ftok_file_path, GET_SEM_SRVC_UTENTI_FTOK_ID(stazione_assegnata));
    if(id_sem_srvc_utenti == -1) {
        LOG_ERROR("OPERATORE", "Impossibile ottenere il semaforo servizio UTENTI della stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
        return 0;
    }

    id_sem_seats_operatori = sem_get(ftok_file_path, GET_SEM_SEATS_OPERATORI_FTOK_ID(stazione_assegnata));
    if(id_sem_seats_operatori == -1) {
        LOG_ERROR("OPERATORE", "Impossibile ottenere il semaforo postazioni di lavoro della stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
        return 0;
    }

    if(shmem_get_ro(ftok_file_path, ID_SHMEM_SSTATUS, &shmem_sstatus) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile ottenere il segmento di memoria dello stato della simulazione!");
        return 0;
    }

    if(shmem_get(ftok_file_path, ID_SHMEM_STAT, &shmem_stat) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile ottenere il segmento di memoria delle statistiche!");
        return 0;
    }

    if(shmem_get(ftok_file_path, ID_SHMEM_STAZIONI, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile ottenere il segmento di memoria delle stazioni!");
        return 0;
    }
    if(shmem_read(stazioni, NUM_STAZIONI_DISTRIBUZIONE, sizeof(Stazione), &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile leggere dal segmento di memoria delle stazioni!");
        return 0;
    }

    if(shmem_get_ro(ftok_file_path, ID_SHMEM_AUX_PAR, &shmem_aux_par) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile ottenere la memoria condivisa dei parametri ausiliari!");
        return 0;
    }
    if(shmem_read(&aux_pars, 1, sizeof(AuxParams), &shmem_aux_par) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile leggere dalla memoria condivisa dei parametri ausiliari!");
        return 0;
    }

    return 1;
}

int aggiorna_statistiche(int *field) {
    if(shmem_read_lock(&stat, 1, sizeof(Statistiche), &shmem_stat) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile leggere le statistiche!");
        return 0;
    }

    (*field)++;
    
    if(shmem_write_release(&stat, 1, sizeof(Statistiche), &shmem_stat) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile scrivere le statistiche!");
        return 0;
    }

    return 1;
}

int assegna_posto_lavoro(int posto) {
    switch(sem_lock_nowait(id_sem_seats_operatori, posto)) {
        case SEM_SUCCESS:
            posto_assegnato = posto;

            // Operatore attivo (solo una volta per giornata)
            if(!operatore_contato) {
                if(!aggiorna_statistiche(&stat.num_operatori_attivi_day)) {
                    return 0;
                }
                operatore_contato = 1;
            }
            break;
        case SEM_ZERO_VAL_ERR:
            break;
        default:
            LOG_ERROR("OPERATORE", "Impossibile bloccare il semaforo delle postazioni di lavoro della stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
            return 0;
    }

    return 1;
}

int cerca_posto_lavoro(void) {
    posto_assegnato = -1;

    LOG_OPR("Cerco un posto disponibile nella stazione %s!", STAZIONE_TO_STR(stazione_assegnata));

    for(int k = 0; k < stazioni[stazione_assegnata].posti_lavoro_totali && posto_assegnato == -1; k++) {
        if(!assegna_posto_lavoro(k)) {
            return 0;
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
    if(!GENERA_PROBABILITA(PROB_VA_IN_PAUSA)) {
        return RET_NO_PAUSE;
    }

    int operatori_attivi = 0;
    for(int i = 0; i < stazioni[stazione_assegnata].posti_lavoro_totali; i++) {
        //Controllo di pause fatte da operatore <= NOF_PAUSE
        //if(count_pause >= NOF_PAUSE) {
        //    LOG_OPR("Ho gia' fatto %d pause oggi, non ne posso fare altre!", NOF_PAUSE);
        //    return RET_NO_PAUSE;
        //}
        //else{
        switch(sem_lock_nowait(id_sem_seats_operatori, i)) {
            case SEM_SUCCESS:
                // Posto vuoto -> Rilascia immediatamente il semaforo
                if(sem_release(id_sem_seats_operatori, i) != SEM_SUCCESS) {
                    LOG_ERROR("OPERATORE", "Impossibile rilasciare il semaforo delle postazioni di lavoro della stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
                    return RET_GENERIC_ERR;
                }
                // count_pause++;
                break;
            case SEM_ZERO_VAL_ERR:
                // Non riesce a fare la lock -> la postazione e' occupata
                operatori_attivi++;
                break;
            default:
                LOG_ERROR("OPERATORE", "Impossibile bloccare il semaforo delle postazioni di lavoro della stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
                return RET_GENERIC_ERR;
        }
        //}
    }

    if(operatori_attivi <= 1) {
        LOG_OPR("Non posso andare in pausa perche' ci sono solo io alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
        return RET_NO_PAUSE;
    }

    LOG_OPR("Vado in pausa dalla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));

    if(sem_release(id_sem_seats_operatori, posto_assegnato) != SEM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile rilasciare il semaforo delle postazioni di lavoro della stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
        return RET_GENERIC_ERR;
    }

    if(mqueue_send(id_mqueue_operatori, MQUEUE_TYPE_POSTO_LAVORO_DISPONIBILE, &posto_assegnato, sizeof(int)) != MQUEUE_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile inviare messaggio nella coda degli OPERATORI della stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
        return RET_GENERIC_ERR;
    }

    posto_assegnato = -1;

    time_t tempo_pausa = genera_valore_intervallo(NUM_MIN_PERIODO_PAUSA, PERCENT_PERIODO_PAUSA) * aux_pars.n_nano_secs;
    sleep_ns(tempo_pausa);

    return RET_SUCCESS;
}

retcode_t processa_richiesta(UserRequest *request) {
    switch(mqueue_receive(id_mqueue_utenti, MQUEUE_TYPE_STD_USER_ARRIVED, request, sizeof(UserRequest))) {
        case MQUEUE_SUCCESS:
            break;
        case MQUEUE_INT_ERR:
            LOG_OPR("La mensa sta chiudendo. Non posso piu' servire gli utenti in coda alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
            return RET_EMPTY_QUEUE;
        default:
            LOG_ERROR("OPERATORE", "Impossibile ricevere la richiesta dell'utente dalla coda messaggi!");
            return RET_GENERIC_ERR;
    }

    if(stazione_assegnata == TS_CASSA) {
        LOG_OPR("Si e' presentato l'utente %d alla %s!", request->user_pid, STAZIONE_TO_STR(stazione_assegnata));
    } else {
        FiltroPiatto categoria = request->filter;
        char *piatto = NULL;

        switch(stazione_assegnata) {
            case TS_PRIMI:
                piatto = stazioni[stazione_assegnata].piatti[request->menu[categoria]];
                break;
            case TS_SECONDI:
                piatto = stazioni[stazione_assegnata].piatti[request->menu[categoria]];
                break;
            case TS_DESSERT:
                if(categoria == FP_DOLCE) {
                    piatto = stazioni[stazione_assegnata].dolci[request->menu[categoria]];
                } else {
                    piatto = stazioni[stazione_assegnata].caffe[request->menu[categoria]];
                }
                break;
            default:
                break;
        }

        LOG_OPR("Si e' presentato l'utente %d alla stazione %s, il quale ha ordinato '%s'!", request->user_pid, STAZIONE_TO_STR(stazione_assegnata), piatto);
    }

    return RET_SUCCESS;
}

int aggiorna_statistiche_servizio(double price, const UserRequest *request) {
    if(shmem_read_lock(&stat, 1, sizeof(Statistiche), &shmem_stat) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile leggere le statistiche!");
        return 0;
    }

    // Aggiorna statistiche: incasso
    stat.incasso_day += price;
    stat.incasso_tot += price;
    
    // Aggiorna tempo di attesa alla cassa
    struct timespec now;
    clock_gettime(CLOCK_REALTIME, &now);
    double tempo_reale_sec = (now.tv_sec - request->tempo_arrivo.tv_sec) + (now.tv_nsec - request->tempo_arrivo.tv_nsec) / 1e9;
    // Conversione tempo reale in minuti simulati
    double tempo_attesa = (tempo_reale_sec / (aux_pars.n_nano_secs / 1e9)) * 60.0;

    stat.tempo_attesa_cassa_totale += tempo_attesa;
    stat.tempo_attesa_cassa_day += tempo_attesa;
    stat.tempo_attesa_totale += tempo_attesa;
    stat.tempo_attesa_day += tempo_attesa;
    stat.num_servizi_cassa_tot++;
    stat.num_servizi_cassa_day++;

    if(shmem_write_release(&stat, 1, sizeof(Statistiche), &shmem_stat) != SHM_SUCCESS) {
        LOG_ERROR("UTENTE", "Impossibile scrivere le statistiche!");
        return 0;
    }

    return 1;
}

int invia_risposta(OperatorResponse *response, const UserRequest *request) {
    if(shmem_read_lock(stazioni, NUM_STAZIONI_DISTRIBUZIONE, sizeof(Stazione), &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile leggere dal segmento di memoria delle stazioni!");
        return 0;
    }

    if(stazione_assegnata == TS_CASSA) {
        response->price = 0;

        for(int i = 0; i < NUM_CATEGORIE_PIATTI; i++) {
            double prezzo;
            switch(i) {
                case FP_PRIMO:
                    prezzo = stazioni[TS_CASSA].prezzo_primi;
                    break;
                case FP_SECONDO:
                    prezzo = stazioni[TS_CASSA].prezzo_secondi;
                    break;
                case FP_DOLCE:
                    prezzo = stazioni[TS_CASSA].prezzo_dessert;
                    break;
                case FP_CAFFE:
                    prezzo = stazioni[TS_CASSA].prezzo_dessert;
                    break;
                default:
                    break;
            }

            if(request->menu[i] != CODICE_PIATTO_NON_SCELTO && request->menu[i] != CODICE_CATEGORIA_FINITA) {
                response->price += prezzo;
            }
        }

        response->sem_idx = posto_assegnato;
        stazioni[TS_CASSA].ricavo_totale += response->price;

        if(!aggiorna_statistiche_servizio(response->price, request)) {
            return 0;
        }
    } else {
        int *quant = NULL;
        switch(request->filter) {
            case FP_PRIMO:
                quant = &stazioni[stazione_assegnata].quant[request->menu[request->filter]];
                break;
            case FP_SECONDO:
                quant = &stazioni[stazione_assegnata].quant[request->menu[request->filter]];
                break;
            case FP_DOLCE:
                quant = &stazioni[stazione_assegnata].quant_dolci[request->menu[request->filter]];
                break;
            case FP_CAFFE:
                quant = &stazioni[stazione_assegnata].quant_caffe[request->menu[request->filter]];
                break;
            default:
                break;
        }

        if(*quant == QT_INFINITA_PIATTI || *quant > 0) {
            response->available = 1;
            response->sem_idx = posto_assegnato;

            if(*quant > 0) {
                (*quant)--;
            }
        } else {
            response->available = 0;
            response->sem_idx = -1;
        }

        /*if(*quant == 0) {
            response->available = 0;
            response->sem_idx = -1;
        } else {
            response->available = 1;
            response->sem_idx = posto_assegnato;

            if(*quant > 0) {
                *quant = *quant - 1;
            }
            
            // Blocco aggiornamento statistiche
            stat.num_piatti_tot++;
            stat.num_piatti_day++;
            
            if(stazione_assegnata == TS_PRIMI) {
                stat.num_primi_piatti_tot++;
                stat.num_primi_piatti_day++;
                
                struct timespec now;
                clock_gettime(CLOCK_REALTIME, &now);
                double tempo_reale_sec = (now.tv_sec - request->tempo_arrivo.tv_sec) + (now.tv_nsec - request->tempo_arrivo.tv_nsec) / 1e9;
                // Conversione tempo reale in minuti simulati
                double tempo_attesa = (tempo_reale_sec / (aux_pars.n_nano_secs / 1e9)) * 60.0;

                stat.tempo_attesa_primi_totale += tempo_attesa;
                stat.tempo_attesa_primi_day += tempo_attesa;
                stat.tempo_attesa_totale += tempo_attesa;
                stat.tempo_attesa_day += tempo_attesa;
                stat.num_servizi_primi_tot++;
                stat.num_servizi_primi_day++;
                
            } else if(stazione_assegnata == TS_SECONDI) {
                stat.num_secondi_piatti_tot++;
                stat.num_secondi_piatti_day++;
                
                struct timespec now;
                clock_gettime(CLOCK_REALTIME, &now);
                double tempo_reale_sec = (now.tv_sec - request->tempo_arrivo.tv_sec) + (now.tv_nsec - request->tempo_arrivo.tv_nsec) / 1e9;
                // Conversione tempo reale in minuti simulati
                double tempo_attesa = (tempo_reale_sec / (aux_pars.n_nano_secs / 1e9)) * 60.0;

                stat.tempo_attesa_secondi_totale += tempo_attesa;
                stat.tempo_attesa_secondi_day += tempo_attesa;
                stat.tempo_attesa_totale += tempo_attesa;
                stat.tempo_attesa_day += tempo_attesa;
                stat.num_servizi_secondi_tot++;
                stat.num_servizi_secondi_day++;
                
            } else if(stazione_assegnata == TS_DESSERT) {
                stat.num_dolci_tot++;
                stat.num_dolci_day++;
                
                struct timespec now;
                clock_gettime(CLOCK_REALTIME, &now);
                double tempo_reale_sec = (now.tv_sec - request->tempo_arrivo.tv_sec) + (now.tv_nsec - request->tempo_arrivo.tv_nsec) / 1e9;
                // Conversione tempo reale in minuti simulati
                double tempo_attesa = (tempo_reale_sec / (aux_pars.n_nano_secs / 1e9)) * 60.0;
                
                stat.tempo_attesa_dolci_totale += tempo_attesa;
                stat.tempo_attesa_dolci_day += tempo_attesa;
                stat.tempo_attesa_totale += tempo_attesa;
                stat.tempo_attesa_day += tempo_attesa;
                stat.num_servizi_dolci_tot++;
                stat.num_servizi_dolci_day++;
            }
        }*/
    }

    /*if(shmem_write(&stat, 1, sizeof(Statistiche), &shmem_stat) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile scrivere le statistiche!");
        return 0;
    }*/

    if(shmem_write_release(stazioni, NUM_STAZIONI_DISTRIBUZIONE, sizeof(Stazione), &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile scrivere nel segmento di memoria delle stazioni!");
        return 0;
    }

    if(mqueue_send(id_mqueue_utenti, request->user_pid, response, sizeof(OperatorResponse))!= MQUEUE_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile inviare la risposta nella coda di messaggi della stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
        return 0;
    }

    if(stazione_assegnata == TS_CASSA || response->available) {
        switch(sem_lock(id_sem_srvc_utenti, posto_assegnato)) {
            case SEM_SUCCESS:
                break;
            case SEM_INT_ERR:
                LOG_OPR("La mensa sta chiudendo e non posso servire il cliente %d!", request->user_pid);
                return 1;
            default:
                LOG_ERROR("OPERATORE", "Impossibile bloccare il semaforo servizio utenti stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
                return 0;
        }
    }

    return 1;
}

int main(int argc, char *argv[]) {
    handle_signal(SIG_EVENTO_MENSA, signal_handler);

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

    id_sem_ctrl_operatori = sem_get(ftok_file_path, ID_SEM_CTRL_OPERATORI);
    if(id_sem_ctrl_operatori == -1) {
        LOG_ERROR("OPERATORE", "Id del semaforo di controllo non valido!");
        exit(EXIT_FAILURE);
    }

    if(sem_lock(id_sem_ctrl_operatori, 0) != SEM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile decrementare il semaforo controllo OPERATORI!");
        exit(EXIT_FAILURE);
    }

    LOG_OPR("Sono stato correttamente assegnato alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
    raise(SIGSTOP);

    if(!load_ipc_resources()) {
        termina_processo();
    }

    for(;;) {
        pause();

        if(stato_simulazione == SSTATUS_END_SIM) {
            break;
        }

        if(stato_simulazione == SSTATUS_START_DAY) {
            operatore_contato = 0;
            if(!cerca_posto_lavoro()) {
                termina_processo();
            }
        }

        if(stato_simulazione == SSTATUS_OPEN) {
            while(stato_simulazione == SSTATUS_OPEN) {
                if(posto_assegnato == -1) {
                    int posto = -1;
                    switch(mqueue_receive(id_mqueue_operatori, MQUEUE_TYPE_POSTO_LAVORO_DISPONIBILE, &posto, sizeof(int))) {
                        case MQUEUE_SUCCESS:
                            break;
                        case MQUEUE_INT_ERR:
                            LOG_OPR("Ero in attesa che si liberasse un posto ma la mensa e' stata chiusa!");
                            continue;
                        default:
                            LOG_ERROR("OPERATORE", "Impossibile leggere dalla coda messaggi degli OPERATORI della stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
                            termina_processo();
                    }

                    LOG_OPR("Si e' liberato un posto alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));

                    if(!assegna_posto_lavoro(posto)) {
                        termina_processo();
                    }
                }

                UserRequest request;
                OperatorResponse response;

                switch(processa_richiesta(&request)) {
                    case RET_SUCCESS:
                        break;
                    case RET_EMPTY_QUEUE:
                        continue;
                    default:
                        LOG_ERROR("OPERATORE", "Impossibile rilasciare il semaforo postazioni!");
                        termina_processo();
                }

                if(!invia_risposta(&response, &request)) {
                    termina_processo();
                }

                LOG_OPR("L'utente %d ha lasciato la stazione %s!", request.user_pid, STAZIONE_TO_STR(stazione_assegnata));

                switch(decisione_pausa()) {
                    case RET_SUCCESS:
                        if(!aggiorna_statistiche(&stat.num_pause_day)) {
                            termina_processo();
                        }
                        break;
                    case RET_NO_PAUSE:
                        break;
                    default:
                        termina_processo();
                }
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