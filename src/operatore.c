#define _GNU_SOURCE

#include <utility.h>
#include <stazione_distribuzione.h>

#include <ipc/message_queue.h>
#include <ipc/semaphores.h>
#include <ipc/shared_memory.h>

#include <errno.h>

// --- GLOBALI ---
volatile int stato_simulazione = -1;

char *ftok_file_path = NULL;

Stazione stazioni[NUM_STAZIONI_DISTRIBUZIONE];

TipoStazione stazione_assegnata = TS_NESSUNA;

int posto_assegnato = -1;
int operatore_contato = 0;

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

// --- ENUM ---
// Enum usata per gli errori di processa_richiesta
typedef enum {
    PR_SUCCESS = 0,
    PR_EMPTY_QUEUE,
    PR_ERROR
} prerr_t;

// --- FUNZIONI ---
void signal_handler(int sig) {
    (void)sig;

    shmem_read((void *)&stato_simulazione, 1, sizeof(int), &shmem_sstatus);
    
    // Azzera il flag per nuovo giorno
    if(stato_simulazione == SSTATUS_START_DAY) {
        operatore_contato = 0;
    }
}

void termina_processo(void) {
    kill(getppid(), SIG_FIGLIO_INT);
    exit(EXIT_FAILURE);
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

    return 1;
}

int assegna_posto_lavoro(int posto) {
    semerr_t semerr = sem_lock_nowait(id_sem_seats_operatori, posto);

    if(semerr == SEM_SUCCESS) {
        posto_assegnato = posto;
        
        // Operatore attivo (solo una volta per giornata)
        if(!operatore_contato) {
            Statistiche stat;
            if(shmem_read(&stat, 1, sizeof(Statistiche), &shmem_stat) != SHM_SUCCESS) {
                LOG_ERROR("OPERATORE", "Impossibile leggere le statistiche!");
                return 0;
            }
            
            stat.num_operatori_attivi_day++;
            stat.num_operatori_attivi_tot++;
            
            if(shmem_write(&stat, 1, sizeof(Statistiche), &shmem_stat) != SHM_SUCCESS) {
                LOG_ERROR("OPERATORE", "Impossibile scrivere le statistiche!");
                return 0;
            }
            
            operatore_contato = 1;
        }
    } else if(semerr == SEM_GENERIC_ERR) {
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

int decisione_pausa(void) {
    if((rand() % 100) >= 30) {
        return 1;
    }

    int operatori_attivi = 0;
    for(int i = 0; i < stazioni[stazione_assegnata].posti_lavoro_totali; i++) {
        semerr_t semerr = sem_lock_nowait(id_sem_seats_operatori, i);

        if(semerr == SEM_ZERO_VAL_ERR) {
            // Non riesce a fare la lock -> la postazione e' occupata
            operatori_attivi++;
        } else if(semerr == SEM_SUCCESS) {
            // Rilascia immediatamente il semaforo
            if(sem_release(id_sem_seats_operatori, i) != SEM_SUCCESS) {
                LOG_ERROR("OPERATORE", "Impossibile rilasciare il semaforo delle postazioni di lavoro della stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
                return 0;
            }
        } else {
            LOG_ERROR("OPERATORE", "Impossibile bloccare il semaforo delle postazioni di lavoro della stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
            return 0;
        }
    }

    if(operatori_attivi <= 1) {
        LOG_OPR("Non posso andare in pausa perche' ci sono solo io alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
        return 1;
    }

    LOG_OPR("Vado in pausa dalla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));

    Statistiche stat;
    if(shmem_read(&stat, 1, sizeof(Statistiche), &shmem_stat) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile leggere le statistiche!");
        return 0;
    }
    
    stat.num_pause_day++;
    stat.num_pause_tot++;
    
    if(shmem_write(&stat, 1, sizeof(Statistiche), &shmem_stat) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile scrivere le statistiche!");
        return 0;
    }

    if(sem_release(id_sem_seats_operatori, posto_assegnato) != SEM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile rilasciare il semaforo delle postazioni di lavoro della stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
        return 0;
    }

    if(mqueue_send(id_mqueue_operatori, MQUEUE_TYPE_POSTO_LAVORO_DISPONIBILE, &posto_assegnato, sizeof(int)) != MQUEUE_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile inviare messaggio nella coda degli OPERATORI della stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
        return 0;
    }

    posto_assegnato = -1;

    sleep_ns(genera_valore_intervallo(15 * 60, 30));

    return 1;
}

prerr_t processa_richiesta(UserRequest *request) {
    mqerr_t mqerr = mqueue_receive(id_mqueue_utenti, MQUEUE_TYPE_STD_USER_ARRIVED, request, sizeof(UserRequest));
    //AGGIUNTA CONDIZIONE DOPO OR
    if(mqerr == MQUEUE_INT_ERR || stato_simulazione == SSTATUS_END_SIM) {
        LOG_OPR("Non ci sono piu' utenti da servire!");
        return PR_EMPTY_QUEUE;
    } else if(mqerr != MQUEUE_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile ricevere la richiesta dell'utente dalla coda messaggi!");
        return PR_ERROR;
    }

    char *nome_piatto = NULL;
    if(stazione_assegnata == TS_PRIMI) {
        nome_piatto = stazioni[stazione_assegnata].piatti[request->menu.primo];
    } else if(stazione_assegnata == TS_SECONDI) {
        nome_piatto = stazioni[stazione_assegnata].piatti[request->menu.secondo];
    } else if(stazione_assegnata == TS_DESSERT) {
        if(request->filter == FP_DOLCE) {
            nome_piatto = stazioni[stazione_assegnata].dolci[request->menu.dolce];
        } else {
            nome_piatto = stazioni[stazione_assegnata].caffe[request->menu.caffe];
        }
    }

    if(stazione_assegnata == TS_CASSA) {
        LOG_OPR("Si e' presentato l'utente %d alla %s!", request->user_pid, STAZIONE_TO_STR(stazione_assegnata));
    } else {
        LOG_OPR("Si e' presentato l'utente %d alla stazione %s, il quale ha ordinato '%s'!", request->user_pid, STAZIONE_TO_STR(stazione_assegnata), nome_piatto);
    }

    return PR_SUCCESS;
}

int invia_risposta(OperatorResponse *response, const UserRequest *request) {
    if(shmem_read(stazioni, NUM_STAZIONI_DISTRIBUZIONE, sizeof(Stazione), &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile leggere dal segmento di memoria delle stazioni!");
        return 0;
    }

    Statistiche stat;
    if(shmem_read(&stat, 1, sizeof(Statistiche), &shmem_stat) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile leggere le statistiche!");
        return 0;
    }


    if(stazione_assegnata == TS_CASSA) {
        response->price = 0;

        if(request->menu.primo != -1) {
            response->price += stazioni[TS_CASSA].prezzo_primi;
        }
        if(request->menu.secondo != -1) {
            response->price += stazioni[TS_CASSA].prezzo_secondi;
        }
        if(request->menu.dolce != -1 || request->menu.caffe != -1) {
            response->price += stazioni[TS_CASSA].prezzo_dessert;
        }

        response->sem_idx = posto_assegnato;

        stazioni[TS_CASSA].ricavo_totale += response->price;
        
        // Aggiorna statistiche: incasso
        stat.incasso_day += response->price;
        stat.incasso_tot += response->price;
        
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
        
    } else {
        int *quant = NULL;

        if(stazione_assegnata == TS_PRIMI) {
            quant = &stazioni[stazione_assegnata].quant[request->menu.primo];
        } else if(stazione_assegnata == TS_SECONDI) {
            quant = &stazioni[stazione_assegnata].quant[request->menu.secondo];
        } else if(stazione_assegnata == TS_DESSERT) {
            if(request->filter == FP_DOLCE) {
                quant = &stazioni[stazione_assegnata].quant_dolci[request->menu.dolce];
            } else {
                quant = &stazioni[stazione_assegnata].quant_caffe[request->menu.caffe];
            }
        }

        if(*quant == 0) {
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
        }
    }

    if(shmem_write(&stat, 1, sizeof(Statistiche), &shmem_stat) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile scrivere le statistiche!");
        return 0;
    }

    if(shmem_write(stazioni, NUM_STAZIONI_DISTRIBUZIONE, sizeof(Stazione), &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile scrivere nel segmento di memoria delle stazioni!");
        return 0;
    }

    if(mqueue_send(id_mqueue_utenti, request->user_pid, response, sizeof(OperatorResponse))!= MQUEUE_SUCCESS) {
        LOG_ERROR("OPERATORE", "Impossibile inviare la risposta nella coda di messaggi della stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
        return 0;
    }

    if(response->available && sem_lock(id_sem_srvc_utenti, posto_assegnato) == SEM_GENERIC_ERR) {
        LOG_ERROR("OPERATORE", "Impossibile bloccare il semaforo servizio utenti stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
        perror("invia risposta");
        return 0;
    }

    //AGGIUNTO
    if(response->available) {
        if(sem_lock(id_sem_srvc_utenti, posto_assegnato) != SEM_SUCCESS) {
            if(stato_simulazione != SSTATUS_OPEN || errno == EINTR || errno == EIDRM || errno == EINVAL || errno == EAGAIN) {
                return 0;
            }
            LOG_ERROR("OPERATORE", "Impossibile bloccare il semaforo servizio utenti! Errno: %d", errno);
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
            if(!cerca_posto_lavoro()) {
                termina_processo();
            }
        }

        if(stato_simulazione == SSTATUS_OPEN) {
            while(stato_simulazione == SSTATUS_OPEN) {
                if(posto_assegnato == -1) {
                    int posto = -1;
                    mqerr_t mqerr = mqueue_receive(id_mqueue_operatori, MQUEUE_TYPE_POSTO_LAVORO_DISPONIBILE, &posto, sizeof(int));
                    if(mqerr == MQUEUE_INT_ERR) {
                        break;
                    }else if(mqerr != MQUEUE_SUCCESS) {
                        LOG_ERROR("OPERATORE", "Impossibile leggere dalla coda messaggi degli OPERATORI della stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
                        termina_processo();
                    }

                    LOG_OPR("Si e' liberato un posto alla stazione %s!", STAZIONE_TO_STR(stazione_assegnata));

                    if(!assegna_posto_lavoro(posto)) {
                        termina_processo();
                    }
                }

                UserRequest request;
                
                //AGGIUNTO
                prerr_t prerr = processa_richiesta(&request);
                if(prerr == PR_EMPTY_QUEUE || stato_simulazione != SSTATUS_OPEN) {
                    if(sem_release(id_sem_seats_operatori, posto_assegnato) != SEM_SUCCESS) {
                        if(stato_simulazione == SSTATUS_OPEN && errno != EINTR && errno != EIDRM && errno != EINVAL) {
                            LOG_ERROR("OPERATORE", "Impossibile rilasciare il semaforo postazioni!");
                            termina_processo();
                        }
                    }
                    break;
                }

                if(prerr == PR_ERROR) {
                    termina_processo();
                } else if(prerr == PR_EMPTY_QUEUE) {
                    if(sem_release(id_sem_seats_operatori, posto_assegnato) != SEM_SUCCESS) {
                        LOG_ERROR("OPERATORE", "Impossibile rilasciare il semaforo di controllo delle postazioni della stazione %s!", STAZIONE_TO_STR(stazione_assegnata));
                        termina_processo();
                    }

                    break;
                }

                OperatorResponse response;
                
                //AGGIUNTO-MODIFICATO
                if(!invia_risposta(&response, &request)) {
                    if(stato_simulazione != SSTATUS_OPEN|| errno == EINTR || errno == EIDRM || errno == EINVAL) {
                        sem_release(id_sem_seats_operatori, posto_assegnato);
                        break; 
                    }
                    
                    termina_processo();
                }

                LOG_OPR("L'utente %d ha lasciato la stazione %s!", request.user_pid, STAZIONE_TO_STR(stazione_assegnata));

                if(!decisione_pausa()) {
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