#include <utility.h>
#include <stazione_distribuzione.h>
#include <statistiche.h>
#include <sim_clock.h>

#include <ipc/shared_memory.h>
#include <ipc/semaphores.h>
#include <ipc/message_queue.h>

// --- MACRO RESPONSABILE ---
// Numero di parametri previsti nel file .conf
#define PARAMETER_NUM 25
// Numero minimo di lavoratori per coprire tutte le postazioni
#define MIN_NOF_WORKERS NUM_STAZIONI_DISTRIBUZIONE
// Numero minimo di nanosecondi in un minuto di simulazione
#define MIN_N_NANO_SECS 60
// Numero massimo di nanosecondi in un minuto di simulazione (tempi non fattibili oltre la soglia)
#define MAX_N_NANO_SECS 60000000000
// Numero massimo di giorni della simulazione
#define MAX_SIM_DURATION 365
// Percentuale utenti con ticket (80%)
#define PRECENT_USR_W_TICKET .8
// Nome file csv delle statistiche
#define NOME_CSV_STATISTICHE "./output/statistiche.csv"

// Ora di inizio lavoro operatori
#define CLK_START_DAY_HH 11
#define CLK_START_DAY_MM 30
// Ora di apertura della mensa
#define CLK_OPEN_HH 12
#define CLK_OPEN_MM  0
// Ora di chiusura della mensa
#define CLK_CLOSE_HH 14
#define CLK_CLOSE_MM  0
// Ora di fine lavoro operatori
#define CLK_END_DAY_HH 14
#define CLK_END_DAY_MM 30
// Range orario refill
#define CLK_REFILL_START_HH 12
#define CLK_REFILL_START_MM 00
#define CLK_REFILL_END_HH   13
#define CLK_REFILL_END_MM   50
#define CLK_REFILL_STEP_MM  10

// --- GLOBALI ---
// Parametri della simulazione
int SIM_DURATION = -1;
int64_t N_NANO_SECS = -1;
int OVERLOAD_THRESHOLD = -1;

int MAX_USERS_PER_GROUP = -1;

int NOF_WORKERS = -1;
int NOF_USERS = -1;
int NOF_WK_SEATS_PRIMI = -1;
int NOF_WK_SEATS_SECONDI = -1;
int NOF_WK_SEATS_COFFEE = -1;
int NOF_WK_SEATS_CASSA = -1;
int NOF_TABLE_SEATS = -1;
int NOF_PAUSE = -1;

int AVG_SRVC_PRIMI = -1;
int AVG_SRVC_SECONDI = -1;
int AVG_SRVC_COFFEE = -1;
int AVG_SRVC_CASSA = -1;

int AVG_REFILL_TIME = -1;
int AVG_REFILL_PRIMI = -1;
int MAX_PORZIONI_PRIMI = -1;
int AVG_REFILL_SECONDI = -1;
int MAX_PORZIONI_SECONDI = -1;

double PRICE_PRIMI = -1;
double PRICE_SECONDI = -1;
double PRICE_COFFEE = -1;

int AVG_SRVC_TICKET = -1;

// Array delle stazioni di distribuzione
Stazione stazioni[NUM_STAZIONI_DISTRIBUZIONE];

// Path del file per la generazione della chiave
char *ftok_file_path = NULL;

// Struttura gestione statistiche
Statistiche stat;

// Process group id dei processi figli (DEVE ESSERE INIZIALIZZATO a 0!)
pid_t pgid_figli = 0;

// Array assegnazioni operatori
TipoStazione *assegnazioni = NULL;

// --- RISORSE IPC ---
// Segmenti di memoria condivisa
shmem_seg shmem_statistiche = EMPTY_SHMEM_SEG;
shmem_seg shmem_stazioni    = EMPTY_SHMEM_SEG;
shmem_seg shmem_par_aux     = EMPTY_SHMEM_SEG;
shmem_seg shmem_sim_status  = EMPTY_SHMEM_SEG;

// Id dei semafori
int id_sem_stdout                                      = -1;
int id_sem_sim_status                                  = -1;
int id_sem_ctrl_operatori                              = -1;
int id_sem_ctrl_utenti                                 = -1;
int id_sem_ctrl_terminali                              = -1;
int id_sem_ticket_utenti                               = -1;
int id_sem_table_seats                                 = -1;
int id_sem_count_opr_wait                              = -1;
int id_sem_seats_operatori[NUM_STAZIONI_DISTRIBUZIONE] = {-1, -1, -1, -1};
int id_sem_srvc_utenti[NUM_STAZIONI_DISTRIBUZIONE]     = {-1, -1, -1, -1};

// Id delle code messaggi
int id_mqueue_comunicazioni_resp                          = -1;
int id_mqueue_ticket_utenti                               = -1;
int id_mqueue_table_seats                                 = -1;
int id_mqueue_seats_operatori[NUM_STAZIONI_DISTRIBUZIONE] = {-1, -1, -1, -1};
int id_mqueue_srvc_utenti[NUM_STAZIONI_DISTRIBUZIONE]     = {-1, -1, -1, -1};
int id_mqueue_assegnazione_operatori                      = -1;

// --- FUNZIONI ---
// Handler dei segnali del responsabile
void signal_handler(int sig) {
    if(sig == SIGTSTP) {
        LOG_ERROR("RESPONSABILE MENSA", "Non mi e' consentito andare in pausa!");
        return;
    }

    char *str_sig = NULL;

    switch(sig) {
        case SIGINT:
            str_sig = "SIGINT";
            break;
        case SIGTERM:
            str_sig = "SIGTERM";
            break;
        case SIGQUIT:
            str_sig = "SIGQUIT";
            break;
        case SIGHUP:
            str_sig = "SIGHUP";
            break;
        default:
            str_sig = "(NULL)";
    }

    LOG_ERROR("RESPONSABILE MENSA", "Intercettato %s. Terminazione simulazione e rilascio risorse ipc!", str_sig);

    exit(EXIT_FAILURE);
}

// Apertura del file
int apertura_file(FILE **file, char const *name, char *method) {
    *file = fopen(name, method);

    if(!*file) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore nell'apertura del file <%s>!", name);
        return 0;
    }

    return 1;
}

// Chiusura del file
int chiusura_file(FILE *file) {
    if(fclose(file) == EOF) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile chiudere il file!");
        return 0;
    }

    return 1;
}

// Imposta il valore di un parametro ad un valore intero
int set_parametro_int(int *p, int value, const char *p_name, size_t *p_count) {
    /**
     * p_count e' necessario per contare quanti parametri sono stati settati,
     * per controllo validita'.
    */
    if(*p != -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Parametro <%s> gia' inizializzato!", p_name);
        return 0;
    }

    *p = value;
    (*p_count)++;

    return 1;
}

// Imposta il valore di un parametro ad un valore reale
int set_parametro_double(double *p, double value, const char *p_name, size_t *p_count) {
    /**
     * p_count e' necessario per contare quanti parametri sono stati settati,
     * per controllo validita'.
    */
    if(*p != -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Parametro <%s> gia' inizializzato!", p_name);
        return 0;
    }

    *p = value;
    (*p_count)++;

    return 1;
}

// Legge il file di input contenete i parametri e inizializza gli stessi.
int recupero_dati(FILE *file){
    char line[MAX_LINE_LEN];
    char *parameter, *str_value, *commento;
    double value;

    size_t parameter_count = 0;

    while(fgets(line, MAX_LINE_LEN, file)) {
        remove_crlf_from_line(line);

        parameter = strtok(line, ": \t\n\v\r");
        str_value = strtok(NULL, ": \t\n\v\r");
        commento = strtok(NULL, ": \t\n\v\r");

        // Linea vuota
        if(!parameter) {
            continue;
        }

        // Commenti
        if(parameter[0] == ';' || parameter[0] == '#') {
            continue;
        } else if(commento && commento[0] != ';' && commento[0] != '#') {
            LOG_ERROR("RESPONSABILE MENSA", "Rilevata una stringa non commentata dopo il valore del parametro <%s>!", parameter);
            return 0;
        }

        // Linea mal formattata
        if(!str_value) {
            LOG_ERROR("RESPONSABILE MENSA", "Linea '%s' mal formattata!", line);
            return 0;
        }

        // Conversione del valore del parametro in numero reale (anche per gli interi
        // per evitare ridondanza di codice)
        if(!string_to_real(str_value, &value)) {
            LOG_ERROR("RESPONSABILE MENSA", "Valore del parametro <%s> non valido!", parameter);
            return 0;
        }

        // Filtraggio parametri ed impostazione dei valori
        if(strequals(parameter, "SIM_DURATION")) {
            if(!set_parametro_int(&SIM_DURATION, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "N_NANO_SECS")) {
            if(N_NANO_SECS != -1) {
                LOG_ERROR("RESPONSABILE MENSA", "Parametro <%s> gia' inizializzato!", parameter);
                return 0;
            }

            N_NANO_SECS = (int64_t)value;
            parameter_count++;
        } else if(strequals(parameter, "OVERLOAD_THRESHOLD")) {
            if(!set_parametro_int(&OVERLOAD_THRESHOLD, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "MAX_USERS_PER_GROUP")) {
            if(!set_parametro_int(&MAX_USERS_PER_GROUP, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "NOF_WORKERS")) {
            if(!set_parametro_int(&NOF_WORKERS, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "NOF_USERS")) {
            if(!set_parametro_int(&NOF_USERS, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "NOF_WK_SEATS_PRIMI")) {
            if(!set_parametro_int(&NOF_WK_SEATS_PRIMI, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "NOF_WK_SEATS_SECONDI")) {
            if(!set_parametro_int(&NOF_WK_SEATS_SECONDI, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "NOF_WK_SEATS_COFFEE")) {
            if(!set_parametro_int(&NOF_WK_SEATS_COFFEE, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "NOF_WK_SEATS_CASSA")) {
            if(!set_parametro_int(&NOF_WK_SEATS_CASSA, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "NOF_TABLE_SEATS")) {
            if(!set_parametro_int(&NOF_TABLE_SEATS, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "NOF_PAUSE")) {
            if(!set_parametro_int(&NOF_PAUSE, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "AVG_SRVC_PRIMI")) {
            if(!set_parametro_int(&AVG_SRVC_PRIMI, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "AVG_SRVC_SECONDI")) {
            if(!set_parametro_int(&AVG_SRVC_SECONDI, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "AVG_SRVC_COFFEE")) {
            if(!set_parametro_int(&AVG_SRVC_COFFEE, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "AVG_SRVC_CASSA")) {
            if(!set_parametro_int(&AVG_SRVC_CASSA, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "AVG_REFILL_TIME")) {
            if(!set_parametro_int(&AVG_REFILL_TIME, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "AVG_REFILL_PRIMI")) {
            if(!set_parametro_int(&AVG_REFILL_PRIMI, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "MAX_PORZIONI_PRIMI")) {
            if(!set_parametro_int(&MAX_PORZIONI_PRIMI, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "AVG_REFILL_SECONDI")) {
            if(!set_parametro_int(&AVG_REFILL_SECONDI, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "MAX_PORZIONI_SECONDI")) {
            if(!set_parametro_int(&MAX_PORZIONI_SECONDI, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "PRICE_PRIMI")) {
            if(!set_parametro_double(&PRICE_PRIMI, value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "PRICE_SECONDI")) {
            if(!set_parametro_double(&PRICE_SECONDI, value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "PRICE_COFFEE")) {
            if(!set_parametro_double(&PRICE_COFFEE, value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "AVG_SRVC_TICKET")) {
            if(!set_parametro_int(&AVG_SRVC_TICKET, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else {
            LOG_ERROR("RESPONSABILE MENSA", "Parametro <%s> non identificato!", parameter);
            return 0;
        }
    }

    // Controllo che tutti i parametri necessari siano stati inizializzati
    if(parameter_count != PARAMETER_NUM) {
        LOG_ERROR("RESPONSABILE MENSA", "Non sono stati inizializzati tutti i parametri!");
        return 0;
    }

    return 1;
}

// Controlla che il valore dei parametri letti sia corretto
int controllo_parametri(void) {
    // Controllo sulla durata della simulazione
    if(SIM_DURATION <= 0 || SIM_DURATION > MAX_SIM_DURATION) {
        LOG_ERROR("RESPONSABILE MENSA", "Il numero di giorni della simulazioni deve essere fra 1 e %d!", MAX_SIM_DURATION);
        return 0;
    }

    // Controllo sul numero di durata (ns) dei minuti
    if(N_NANO_SECS < MIN_N_NANO_SECS || N_NANO_SECS > MAX_N_NANO_SECS) {
        LOG_ERROR("RESPONSABILE MENSA", "Il valore, in nanosecondi, della durata di un minuto deve essere fra %d e %.0e!", MIN_N_NANO_SECS, (double)MAX_N_NANO_SECS);
        return 0;
    }

    // Controllo sul valore di soglia degli utenti in attesa
    if(OVERLOAD_THRESHOLD < 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Il valore della soglia di sovraccarico deve essere pari o superiore a 0!");
        return 0;
    }

    // Controllo sul valore di numero utenti massimo per gruppo
    if(MAX_USERS_PER_GROUP <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Il valore del numero massimo di utenti per gruppo deve essere pari o superiore a 1!");
        return 0;
    }

    //Controllo sul numero minimo di lavoratori
    if(NOF_WORKERS < MIN_NOF_WORKERS) {
        LOG_ERROR("RESPONSABILE MENSA", "Il numero di operatori deve essere pari o superiore a %d!", MIN_NOF_WORKERS);
        return 0;
    }

    //Controllo sul numero minimo di utenti
    if(NOF_USERS <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Il numero di utenti deve essere pari o superiore a 1!");
        return 0;
    }

    // Controllo sul numero di posti di lavoro per gli operatori
    if(NOF_WK_SEATS_PRIMI <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Il numero di posti nella stazione primi deve essere pari o superiore a 1!");
        return 0;
    }
    if(NOF_WK_SEATS_SECONDI <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Il numero di posti nella stazione secondi deve essere pari o superiore a 1!");
        return 0;
    }
    if(NOF_WK_SEATS_COFFEE <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Il numero di posti nella stazione caffe' deve essere pari o superiore a 1!");
        return 0;
    }
    if(NOF_WK_SEATS_CASSA <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Il numero di posti nella stazione cassa deve essere pari o superiore a 1!");
        return 0;
    }

    // Controllo valore numero di tavoli
    if(NOF_TABLE_SEATS <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Il numero di posti dei tavoli deve essere pari o superiore a 1!");
        return 0;
    }

    // Controllo del valore di pause giornaliere
    if(NOF_PAUSE <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Il numero di pause deve essere pari o superiore a 1!");
        return 0;
    }

    // Controllo dei valori medi per tipologia servizio
    if(AVG_SRVC_PRIMI <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Il valore, in secondi, del tempo medio erogazione primi deve essere pari o superiore a 1!");
        return 0;
    }
    if(AVG_SRVC_SECONDI <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Il valore, in secondi, del tempo medio erogazione secondi deve essere pari o superiore a 1!");
        return 0;
    }
    if(AVG_SRVC_COFFEE <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Il valore, in secondi, del tempo medio erogazione caffe' deve essere pari o superiore a 1!");
        return 0;
    }
    if(AVG_SRVC_CASSA <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Il valore, in secondi, del tempo medio servizio cassa deve essere pari o superiore a 1!");
        return 0;
    }

    // Controllo sil valore medio tempo di rifornimento
    if(AVG_REFILL_TIME <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Il valore, in secondi, del tempo di rifornimento deve essere pari o superiore a 1!");
        return 0;
    }

    // Controllo valori di rifornimento periodico e numero massimo rifornimento giornaliero primi
    if(MAX_PORZIONI_PRIMI <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Il valore massimo del rifornimento giornaliero primi deve essere pari o superiore a 1!");
        return 0;
    }
    if(AVG_REFILL_PRIMI <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Il valore del rifornimento periodico primi deve essere pari o superiore a 1!");
        return 0;
    }

    // Controllo valori di rifornimento periodico e numero massimo rifornimento giornaliero secondi
    if(MAX_PORZIONI_SECONDI <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Il valore massimo del rifornimento giornaliero secondi deve essere pari o superiore a 1!");
        return 0;
    }
    if(AVG_REFILL_SECONDI <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Il valore del rifornimento periodico secondi deve essere pari o superiore a 1!");
        return 0;
    }

    // Controllo valori dei prezzi
    if(PRICE_PRIMI < 0.01) {
        LOG_ERROR("RESPONSABILE MENSA", "Il valore del prezzo dei primi deve essere pari o superiore a $ 0.01!");
        return 0;
    }
    if(PRICE_SECONDI < 0.01) {
        LOG_ERROR("RESPONSABILE MENSA", "Il valore del prezzo dei secondi deve essere pari o superiore a $ 0.01!");
        return 0;
    }
    if(PRICE_COFFEE < 0.01) {
        LOG_ERROR("RESPONSABILE MENSA", "Il valore del prezzo dei caffe' deve essere pari o superiore a $ 0.01!");
        return 0;
    }

    // Controllo tempo medio validazione biglietto
    if(AVG_SRVC_TICKET <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Il valore, in secondi, del tempo validazione biglietto deve essere pari o superiore a 1!");
        return 0;
    }

    return 1;
}

// Legge il file menu.txt (argv[2]) e popola la struct Menu
int leggi_menu(FILE *file_menu) {
    char line[MAX_LINE_LEN];
    // -1: nessuna, 0: primi, 1: secondi, 2: dolci, 3: caffe'
    int categoria_corrente = -1;

    stazioni[TS_PRIMI].num_piatti = 0;
    stazioni[TS_SECONDI].num_piatti = 0;
    stazioni[TS_CAFFE].num_piatti = 0;

    while(fgets(line, MAX_LINE_LEN, file_menu)) {
        remove_crlf_from_line(line);

        // Linea vuota
        if(strequals(line, "")) {
            continue;
        }

        // Filtro gli header e i piatti nel menu
        if(line[0] == '-') {
            // Verifica ordine corretto della tipologia dei piatti
            if(strequals(line, "- PRIMI -")) {
                if(categoria_corrente != -1) {
                    LOG_ERROR("RESPONSABILE MENSA", "Categoria primi duplicata o in posizione errata!");
                    return 0;
                }

                categoria_corrente = 0;
            } else if(strequals(line, "- SECONDI -")) {
                if(categoria_corrente != 0) {
                    LOG_ERROR("RESPONSABILE MENSA", "Categoria secondi duplicata, in posizione errata o categoria primi mancante!");
                    return 0;
                }

                categoria_corrente = 1;
            } else if(strequals(line, "- DOLCI -")) {
                if(categoria_corrente != 1) {
                    LOG_ERROR("RESPONSABILE MENSA", "Categoria dolci duplicata, in posizione errata o categoria secondi mancante!");
                    return 0;
                }

                categoria_corrente = 2;
            } else if(strequals(line, "- CAFFE' -")) {
                if(categoria_corrente != 2) {
                    LOG_ERROR("RESPONSABILE MENSA", "Categoria caffe' duplicata, in posizione errata o categoria dolci mancante!");
                    return 0;
                }

                categoria_corrente = 3;
            } else {
                LOG_ERROR("RESPONSABILE MENSA", "Categoria <%s> non valida o mal formattata!", line);
                return 0;
            }
        } else {
            switch(categoria_corrente) {
                case 0:
                    if(stazioni[TS_PRIMI].num_piatti >= MAX_DISHES) {
                        LOG_ERROR("RESPONSABILE MENSA", "Numero massimo di primi raggiunto!");
                        return 0;
                    }

                    strcpy(stazioni[TS_PRIMI].piatti[stazioni[TS_PRIMI].num_piatti], line);
                    stazioni[TS_PRIMI].quant[stazioni[TS_PRIMI].num_piatti] = 0;
                    stazioni[TS_PRIMI].num_piatti++;
                    break;

                case 1:
                    if(stazioni[TS_SECONDI].num_piatti >= MAX_DISHES) {
                        LOG_ERROR("RESPONSABILE MENSA", "Numero massimo di secondi raggiunto!");
                        return 0;
                    }

                    strcpy(stazioni[TS_SECONDI].piatti[stazioni[TS_SECONDI].num_piatti], line);
                    stazioni[TS_SECONDI].quant[stazioni[TS_SECONDI].num_piatti] = 0;
                    stazioni[TS_SECONDI].num_piatti++;
                    break;

                case 2:
                    if(stazioni[TS_CAFFE].num_piatti >= MAX_DISHES) {
                        LOG_ERROR("RESPONSABILE MENSA", "Numero massimo di dolci raggiunto!");
                        return 0;
                    }

                    strcpy(stazioni[TS_CAFFE].piatti[stazioni[TS_CAFFE].num_piatti], line);
                    stazioni[TS_CAFFE].quant[stazioni[TS_CAFFE].num_piatti] = QT_INFINITA_PIATTI;
                    stazioni[TS_CAFFE].num_piatti++;
                    break;

                case 3:
                    if(stazioni[TS_CAFFE].num_piatti >= MAX_DISHES) {
                        LOG_ERROR("RESPONSABILE MENSA", "Numero massimo di caffe' raggiunto!");
                        return 0;
                    }

                    strcpy(stazioni[TS_CAFFE].piatti[stazioni[TS_CAFFE].num_piatti], line);
                    stazioni[TS_CAFFE].quant[stazioni[TS_CAFFE].num_piatti] = QT_INFINITA_PIATTI;
                    stazioni[TS_CAFFE].num_piatti++;
                    break;

                // Piatti senza categoria
                default:
                    LOG_ERROR("RESPONSABILE MENSA", "Individuati dei piatti non categorizzati!");
                    return 0;
                    break;
            }
        }
    }

    // Controllo numero di categorie esatte
    if(categoria_corrente != 3) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero di categorie errato!");
        return 0;
    }

    // Controllo numero minimo di piatti per categoria
    if(stazioni[TS_PRIMI].num_piatti < MIN_DISHES_PRIMI_SECONDI) {
        LOG_ERROR("RESPONSABILE MENSA", "Il numero di primi deve essere pari o superiore a %d!", MIN_DISHES_PRIMI_SECONDI);
        return 0;
    }
    if(stazioni[TS_SECONDI].num_piatti < MIN_DISHES_PRIMI_SECONDI) {
        LOG_ERROR("RESPONSABILE MENSA", "Il numero di secondi deve essere pari o superiore a %d!", MIN_DISHES_PRIMI_SECONDI);
        return 0;
    }
    if(stazioni[TS_CAFFE].num_piatti < MIN_DISHES_DOLCI) {
        LOG_ERROR("RESPONSABILE MENSA", "Il numero di dolci deve essere pari o superiore a %d!", MIN_DISHES_DOLCI);
        return 0;
    }
    if(stazioni[TS_CAFFE].num_piatti < MIN_DISHES_CAFFE) {
        LOG_ERROR("RESPONSABILE MENSA", "Il numero di caffe' deve essere pari o superiore a %d!", MIN_DISHES_CAFFE);
        return 0;
    }

    return 1;
}

// Inizializza la struttura delle stazioni ritiro piatti
void inizializza_stazioni(void) {
    stazioni[TS_PRIMI].tempo_medio_servizio = AVG_SRVC_PRIMI;
    stazioni[TS_PRIMI].posti_lavoro_totali = NOF_WK_SEATS_PRIMI;

    stazioni[TS_SECONDI].tempo_medio_servizio = AVG_SRVC_SECONDI;
    stazioni[TS_SECONDI].posti_lavoro_totali = NOF_WK_SEATS_SECONDI;

    stazioni[TS_CAFFE].tempo_medio_servizio = AVG_SRVC_COFFEE;
    stazioni[TS_CAFFE].posti_lavoro_totali = NOF_WK_SEATS_COFFEE;

    stazioni[TS_CASSA].tempo_medio_servizio = AVG_SRVC_CASSA;
    stazioni[TS_CASSA].posti_lavoro_totali = NOF_WK_SEATS_CASSA;
    stazioni[TS_CASSA].prezzi[TS_PRIMI] = PRICE_PRIMI;
    stazioni[TS_CASSA].prezzi[TS_SECONDI] = PRICE_SECONDI;
    stazioni[TS_CASSA].prezzi[TS_CAFFE] = PRICE_COFFEE;
}

// Inizializza tutte le risorse IPC necessarie (semafori, code di messaggi, segmenti di memoria condivisa)
int inizializza_risorse_ipc(void) {
    // -- SEGMENTI DI MEMORIA CONDIVISA --
    if(shmem_create(1, sizeof(Statistiche), ftok_file_path, KEY_SHMEM_STATISTICHE, &shmem_statistiche) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione memoria condivisa statistiche!");
        return 0;
    }

    if(shmem_create(NUM_STAZIONI_DISTRIBUZIONE, sizeof(Stazione), ftok_file_path, KEY_SHMEM_STAZIONI, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione memoria condivisa stazioni!");
        return 0;
    }
    inizializza_stazioni();
    if(shmem_write(&stazioni, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore scrittura in memoria condivisa stazioni!");
        return 0;
    }

    if(shmem_create(1, sizeof(AuxParams), ftok_file_path, KEY_SHMEM_PARAMETRI_AUSILIARI, &shmem_par_aux) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione memoria condivisa parametri ausiliari!");
        return 0;
    }
    AuxParams aux = {
        .n_nano_secs = (uint64_t)N_NANO_SECS,
        .avg_srvc_ticket = AVG_SRVC_TICKET,
        .nof_pause = NOF_PAUSE
    };
    if(shmem_write(&aux, &shmem_par_aux) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore scrittura in memoria condivisa parametri ausiliari!");
        return 0;
    }

    if(shmem_create(1, sizeof(int), ftok_file_path, KEY_SHMEM_SIM_STATUS, &shmem_sim_status) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione memoria condivisa stato simulazione!");
        return 0;
    }
    if(shmem_write(&(int){SIM_STATUS_INIT_RESPONSABILE}, &shmem_sim_status) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore scrittura in memoria condivisa stato simulazione!");
        return 0;
    }

    // -- SEMAFORI --
    id_sem_stdout = sem_create(1, ftok_file_path, KEY_SEM_STDOUT);
    if(id_sem_stdout == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione semaforo controllo stdout!");
        return 0;
    }
    if(sem_set_value(id_sem_stdout, 0, 1) != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore impostazione semaforo controllo stdout!");
        return 0;
    }

    id_sem_sim_status = sem_create(NUM_TIPO_PROCESSI, ftok_file_path, KEY_SEM_SIM_STATUS);
    if(id_sem_sim_status == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione semaforo controllo stato simulazione");
        return 0;
    }

    id_sem_ctrl_operatori = sem_create(1, ftok_file_path, KEY_SEM_CTRL_OPERATORI);
    if(id_sem_ctrl_operatori == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione semaforo controllo operatori!");
        return 0;
    }

    id_sem_ctrl_utenti = sem_create(1, ftok_file_path, KEY_SEM_CTRL_UTENTI);
    if(id_sem_ctrl_utenti == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione semaforo controllo utenti!");
        return 0;
    }

    id_sem_ctrl_terminali = sem_create(1, ftok_file_path, KEY_SEM_CTRL_TERMINALI);
    if(id_sem_ctrl_terminali == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione semaforo controllo terminali!");
        return 0;
    }

    id_sem_ticket_utenti = sem_create(1, ftok_file_path, KEY_SEM_TICKET_UTENTI);
    if(id_sem_ticket_utenti == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione semaforo controllo timbratrice");
        return 0;
    }

    id_sem_table_seats = sem_create(1, ftok_file_path, KEY_SEM_TABLE_SEATS);
    if(id_sem_table_seats == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione semaforo controllo tavoli!");
        return 0;
    }

    id_sem_count_opr_wait = sem_create(NUM_STAZIONI_DISTRIBUZIONE, ftok_file_path, KEY_SEM_COUNT_OPR_WAIT);
    if(id_sem_count_opr_wait == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione semaforo conteggio operatori in attesa!");
        return 0;
    }

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        int n_sem;
        char key_opr, key_usr;

        switch(s) {
            case TS_PRIMI:
                n_sem = NOF_WK_SEATS_PRIMI;
                key_opr = KEY_SEM_SEATS_OPERATORI_PRIMI;
                key_usr = KEY_SEM_SRVC_UTENTI_PRIMI;
                break;
            case TS_SECONDI:
                n_sem = NOF_WK_SEATS_SECONDI;
                key_opr = KEY_SEM_SEATS_OPERATORI_SECONDI;
                key_usr = KEY_SEM_SRVC_UTENTI_SECONDI;
                break;
            case TS_CAFFE:
                n_sem = NOF_WK_SEATS_COFFEE;
                key_opr = KEY_SEM_SEATS_OPERATORI_CAFFE;
                key_usr = KEY_SEM_SRVC_UTENTI_CAFFE;
                break;
            case TS_CASSA:
                n_sem = NOF_WK_SEATS_CASSA;
                key_opr = KEY_SEM_SEATS_OPERATORI_CASSA;
                key_usr = KEY_SEM_SRVC_UTENTI_CASSA;
                break;
            default:
                break;
        }

        id_sem_seats_operatori[s] = sem_create(n_sem, ftok_file_path, key_opr);
        if(id_sem_seats_operatori[s] == -1) {
            LOG_ERROR("RESPONSABILE MENSA", "Errore creazione semaforo controllo postazioni operatori stazione %s!", STAZIONE_TO_STR(s));
            return 0;
        }

        id_sem_srvc_utenti[s] = sem_create(n_sem, ftok_file_path, key_usr);
        if(id_sem_srvc_utenti[s] == -1) {
            LOG_ERROR("RESPONSABILE MENSA", "Errore creazione semaforo controllo servizio utenti stazione %s!", STAZIONE_TO_STR(s));
            return 0;
        }
    }

    // -- CODE DI MESSAGGI --
    id_mqueue_comunicazioni_resp = mqueue_create(ftok_file_path, KEY_MQUEUE_COMUNICAZIONI_RESP);
    if(id_mqueue_comunicazioni_resp == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione coda messaggi comunicazioni responsabile!");
        return 0;
    }

    id_mqueue_ticket_utenti = mqueue_create(ftok_file_path, KEY_MQUEUE_TICKET_UTENTI);
    if(id_mqueue_ticket_utenti == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione coda messaggi timbratrice!");
        return 0;
    }

    id_mqueue_table_seats = mqueue_create(ftok_file_path, KEY_MQUEUE_TABLE_SEATS);
    if(id_mqueue_table_seats == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione coda messaggi tavoli!");
        return 0;
    }

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        char key_opr;
        char key_usr;

        switch(s) {
            case TS_PRIMI:
                key_opr = KEY_MQUEUE_SEATS_OPERATORI_PRIMI;
                key_usr = KEY_MQUEUE_SRVC_UTENTI_PRIMI;
                break;
            case TS_SECONDI:
                key_opr = KEY_MQUEUE_SEATS_OPERATORI_SECONDI;
                key_usr = KEY_MQUEUE_SRVC_UTENTI_SECONDI;
                break;
            case TS_CAFFE:
                key_opr = KEY_MQUEUE_SEATS_OPERATORI_CAFFE;
                key_usr = KEY_MQUEUE_SRVC_UTENTI_CAFFE;
                break;
            case TS_CASSA:
                key_opr = KEY_MQUEUE_SEATS_OPERATORI_CASSA;
                key_usr = KEY_MQUEUE_SRVC_UTENTI_CASSA;
                break;
            default:
                break;
        }

        id_mqueue_seats_operatori[s] = mqueue_create(ftok_file_path, key_opr);
        if(id_mqueue_seats_operatori[s] == -1) {
            LOG_ERROR("RESPONSABILE MENSA", "Errore creazione coda messaggi postazioni operatori stazione %s!", STAZIONE_TO_STR(s));
            return 0;
        }

        id_mqueue_srvc_utenti[s] = mqueue_create(ftok_file_path, key_usr);
        if(id_mqueue_srvc_utenti[s] == -1) {
            LOG_ERROR("RESPONSABILE MENSA", "Errore creazione coda messaggi servizio utenti stazione %s!", STAZIONE_TO_STR(s));
            return 0;
        }
    }

    id_mqueue_assegnazione_operatori = mqueue_create(ftok_file_path, KEY_MQUEUE_ASSEGNAZIONE_OPERATORI);
    if(id_mqueue_assegnazione_operatori == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione coda messaggi assegnazioni operatori!");
        return 0;
    }

    return 1;
}

// Funzione che libera tutte le risorse allocate e uccide i processi operatore e utenti
void libera_risorse_ipc(void) {
    // Invio segnale kill a operatore e utente (evita di lasciare processi zombi)
    kill(-pgid_figli, SIGTERM);

    // Rilascio allocazioni sull'heap
    if(assegnazioni) {
        free(assegnazioni);
    }

    // Rilascio risorse IPC
    // -- SEGMENTI DI MEMORIA CONDIVISA --
    shmem_destroy(&shmem_statistiche);
    shmem_destroy(&shmem_stazioni);
    shmem_destroy(&shmem_par_aux);
    shmem_destroy(&shmem_sim_status);

    // -- SEMAFORI --
    sem_destroy(id_sem_stdout); id_sem_stdout = -1; // IMPORTANTE!!!
    sem_destroy(id_sem_sim_status);
    sem_destroy(id_sem_ctrl_operatori);
    sem_destroy(id_sem_ctrl_utenti);
    sem_destroy(id_sem_ctrl_terminali);
    sem_destroy(id_sem_ticket_utenti);
    sem_destroy(id_sem_table_seats);
    sem_destroy(id_sem_count_opr_wait);

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        sem_destroy(id_sem_seats_operatori[s]);
        sem_destroy(id_sem_srvc_utenti[s]);
    }

    // -- CODE DI MESSAGGI --
    mqueue_destroy(id_mqueue_comunicazioni_resp);
    mqueue_destroy(id_mqueue_ticket_utenti);
    mqueue_destroy(id_mqueue_table_seats);

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        mqueue_destroy(id_mqueue_seats_operatori[s]);
        mqueue_destroy(id_mqueue_srvc_utenti[s]);
    }

    mqueue_destroy(id_mqueue_assegnazione_operatori);

    LOG_RSP(id_sem_stdout, "Tutte le risorse IPC sono state distrutte!");
}

// Inizializza l'array delle assegnazioni
void inizializza_array_assegnazioni(int nof_workers) {
    // Assegnazione numero minimo di lavoratori per coprire tutte le postazioni
    int offset = 0;
    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        assegnazioni[offset] = s;
        offset++;
    }

    int restanti = nof_workers - MIN_NOF_WORKERS;

    // Assegnazione lavoratori restanti in base alla priorita'
    double prior[NUM_STAZIONI_DISTRIBUZIONE] = {
        AVG_SRVC_PRIMI, AVG_SRVC_SECONDI, AVG_SRVC_COFFEE, AVG_SRVC_CASSA
    };
    double somma_prior = 0;
    for(int i = 0; i < NUM_STAZIONI_DISTRIBUZIONE; i++) {
        somma_prior += prior[i];
    }

    // Assegna proporzionalmente gli operatori.
    // Effettua una divisione con troncamento, tenendo traccia dei resti
    int operatori_assegnati = 0;
    double scarti[NUM_STAZIONI_DISTRIBUZIONE];
    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        double quota = restanti * prior[s] / somma_prior;
        for(int j = 0; j < (int)quota; j++) {
            assegnazioni[offset] = s;
            offset++;
        }
        scarti[s] = quota - (int)quota;
        operatori_assegnati += (int)quota;
    }

    // Assegna operatori rimanenti tenendo conto degli scarti delle divisioni precedenti
    restanti -= operatori_assegnati;
    for(int i = 0; i < restanti; i++) {
        TipoStazione s = TS_PRIMI;
        for(TipoStazione j = TS_SECONDI; j <= TS_CASSA; j++) {
            if(scarti[j] > scarti[s]) {
                s = j;
            }
        }

        assegnazioni[offset] = s;
        offset++;

        scarti[s] = -1;
    }
}

// Mescola l'array delle assegnazioni e assegna gli operatori
int assegna_operatori(int nof_workers) {
    OSPRequest request = {
        .type = OSP_TYP_ASSIGN_OPR,
        .client = getpid(),
        .payload = TS_NESSUNA
    };
    OSPResponse response;

    // Mescola l'array
    for(int i = nof_workers - 1; i > 0; i--) {
        int random_index = rand() % (i + 1);
        
        TipoStazione tmp = assegnazioni[i];
        assegnazioni[i] = assegnazioni[random_index];
        assegnazioni[random_index] = tmp;
    }

    // Comunica agli operatori le assegnazioni
    for(int i = 0; i < nof_workers; i++) {
        request.payload = assegnazioni[i];

        if(mqueue_send(id_mqueue_assegnazione_operatori, request.type, &request, sizeof(request)) != MQUEUE_SUCCESS) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile inviare messaggi nella coda assegnazioni operatori!");
            return 0;
        }

        if(mqueue_receive(id_mqueue_assegnazione_operatori, getpid(), &response, sizeof(response)) != MQUEUE_SUCCESS) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile ricevere messaggi dalla coda assegnazioni operatori!");
            return 0;
        }

        // DEBUG
        if(response.type == OSP_CODE_ERROR) {
            LOG_ERROR("RESPONSABILE MENSA", "L'operatore %d ha ricevuto tipo stazione NESSUNA, nell'array c'e' %s", response.server, STAZIONE_TO_STR(assegnazioni[i]));
        }
    }

    return 1;
}

// Effettua una fork() sul responsabile ed esegue il figlio con execve
int crea_sub_processo(const char *process, char *const *argv, pid_t *pgid) {
    pid_t pid = fork();
    switch(pid) {
        case -1:
            return 0;

        case 0:
            setpgid(pid, *pgid);
            execve(process, argv, NULL);
            return 0;

        default:
            setpgid(pid, *pgid);

            if(*pgid == 0) {
                *pgid = pid;
            }
    }

    return 1;
}

// Crea i processi di tipo operatore
int inizializza_operatori(int nof_workers) {
    for(int i = 0; i < nof_workers; i++) {
        char *argv_operatore[ARG_COUNT_OPERATORE + 1] = {
            "operatore",
            ftok_file_path,
            NULL
        };

        if(!crea_sub_processo("./bin/operatore", argv_operatore, &pgid_figli)) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare operatore!");
            return 0;
        }
    }

    return 1;
}

// Crea i processi di tipo utente
int inizializza_utenti(int nof_users) {
    char str_flag_ticket[MAX_LINE_LEN];
    char str_id_gruppo[MAX_LINE_LEN];

    for(int k = 0; k < nof_users; k++) {
        snprintf(str_flag_ticket, MAX_LINE_LEN, "%d", k < nof_users * PRECENT_USR_W_TICKET ? 1 : 0);
        snprintf(str_id_gruppo, MAX_LINE_LEN, "0");

        char *argv_utente[ARG_COUNT_UTENTE + 1] = {
            "utente",
            ftok_file_path,
            str_flag_ticket,
            str_id_gruppo,
            NULL
        };

        if(!crea_sub_processo("./bin/utente", argv_utente, &pgid_figli)) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare utente!");
            return 0;
        }
    }

    return 1;
}

// Crea i processi di tipo terminale
int inizializza_terminali(char *const *labels, int n) {
    for(int k = 0; k < n; k++) {
        char *argv_terminale[ARG_COUNT_TERMINALE + 1] = {
            "terminale",
            ftok_file_path,
            labels[k],
            NULL
        };

        if(!crea_sub_processo("./bin/terminale", argv_terminale, &pgid_figli)) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare terminale!");
            return 0;
        }
    }

    return 1;
}

int attendi_inizializzazione_operatori(int nof_workers) {
    if(sem_set_value(id_sem_ctrl_operatori, 0, nof_workers) != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile impostare il valore del semaforo di controllo degli operatori!");
        return 0;
    }

    switch(sem_wait_zero(id_sem_ctrl_operatori, 0, TIMEOUT_VALUE_SEM)) {
        case SEM_SUCCESS:
            LOG_RSP(id_sem_stdout, "Tutti gli operatori sono stati inizializzati!");
            break;
        case SEM_TIMEOUT_ERR:
            LOG_ERROR("RESPONSABILE MENSA", "Non sono stati inizializzati tutti gli operatori!");
            return 0;
        default:
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile effettuare l'attesa sul semaforo controllo operatori!");
            return 0;
    }

    return 1;
}

int attendi_inizializzazione_utenti(int nof_users) {
    if(sem_set_value(id_sem_ctrl_utenti, 0, nof_users) != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile impostare il valore del semaforo di controllo degli utenti!");
        return 0;
    }

    switch(sem_wait_zero(id_sem_ctrl_utenti, 0, TIMEOUT_VALUE_SEM)) {
        case SEM_SUCCESS:
            LOG_RSP(id_sem_stdout, "Tutti gli utenti sono stati inizializzati!");
            break;
        case SEM_TIMEOUT_ERR:
            LOG_ERROR("RESPONSABILE MENSA", "Non sono stati inizializzati tutti gli utenti!");
            return 0;
        default:
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile effettuare l'attesa sul semaforo controllo utenti!");
            return 0;
    }

    return 1;
}

int attendi_inizializzazione_terminali(int n) {
    if(sem_set_value(id_sem_ctrl_terminali, 0, n) != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile impostare il valore del semaforo di controllo degli terminali!");
        return 0;
    }

    switch(sem_wait_zero(id_sem_ctrl_terminali, 0, TIMEOUT_VALUE_SEM)) {
        case SEM_SUCCESS:
            LOG_RSP(id_sem_stdout, "Tutti i terminali sono stati inizializzati!");
            break;
        case SEM_TIMEOUT_ERR:
            LOG_ERROR("RESPONSABILE MENSA", "Non sono stati inizializzati tutti i terminali!");
            return 0;
        default:
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile effettuare l'attesa sul semaforo controllo terminali!");
            return 0;
    }

    return 1;
}

// Rifornisce le scorte di primi e secondi
int refill_stazioni_primi_secondi(SimClock *clock) {
    // Legge i valori delle stazioni e blocca la memoria
    if(shmem_read_lock(stazioni, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile leggere dalla memoria condivisa delle stazioni!");
        return 0;
    }

    int refill_primi = 0;
    int refill_secondi = 0;
    uint64_t t_refill;

    // Refill stazione primi
    for(int k = 0; k < stazioni[TS_PRIMI].num_piatti; k++) {
        if(stazioni[TS_PRIMI].quant[k] < MAX_PORZIONI_PRIMI) {
            stazioni[TS_PRIMI].quant[k] += genera_valore_intervallo_percent(AVG_REFILL_PRIMI, PERCENT_AVG_SRVC_PRIMI);
            refill_primi = 1;
        }
    }

    if(refill_primi) {
        t_refill = (uint64_t)genera_valore_intervallo_percent(AVG_REFILL_TIME, PERCENT_AVG_REFILL_TIME) * N_NANO_SECS / 60ULL;
        sleep_ns(t_refill);
    }

    // Refill stazione secondi
    for(int k = 0; k < stazioni[TS_SECONDI].num_piatti; k++) {
        if(stazioni[TS_SECONDI].quant[k] < MAX_PORZIONI_SECONDI) {
            stazioni[TS_SECONDI].quant[k] += genera_valore_intervallo_percent(AVG_REFILL_SECONDI, PERCENT_AVG_SRVC_SECONDI);
            refill_secondi = 1;
        }
    }

    if(refill_secondi) {
        t_refill = (uint64_t)genera_valore_intervallo_percent(AVG_REFILL_TIME, PERCENT_AVG_REFILL_TIME) * N_NANO_SECS / 60ULL;
        sleep_ns(t_refill);
    }

    // Refill stazione caffe'
    for(int k = 0; k < stazioni[TS_CAFFE].num_piatti ; k++) {
        stazioni[TS_CAFFE].quant[k] = QT_INFINITA_PIATTI;
    }

    // Aggiorna le stazioni e rilascia la memoria
    if(shmem_write_release(stazioni, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile scrivere nella memoria condivisa delle stazioni!");
        return 0;
    }

    if(refill_primi || refill_secondi) {
        LOG_RSP(id_sem_stdout, "(%02d:%02d) Effettuato refill nelle stazioni primi-secondi!" , get_clock_hours(clock), get_clock_minutes(clock));
    }

    return 1;
}

// Funzione che gestisce le comunicazioni dirette al RESPONSABILE MENSA
int gestione_comunicazioni_in_entrata(void) {
    MCPRequest request;
    MCPResponse response;

    mqerr_t err = mqueue_receive_nowait(id_mqueue_comunicazioni_resp, -MCP_TYP_COMM_DISRD, &request, sizeof(MCPRequest));

    if(err == MQUEUE_GENERIC_ERR) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile ricevere messaggi dalla coda per la comunicazione con il responsabile!");
        return 0;
    } else if(err == MQUEUE_EMPTY_ERR) {
        return 1;
    }

    // Lettura dello stato della simulazione
    int stato_simulazione;

    if(shmem_read(&stato_simulazione, &shmem_sim_status) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile leggere dalla memoria condivisa dello stato della simulazione!");
        return 0;
    }

    response = (MCPResponse){
        .type = request.client,
        .server = getpid(),
        .status_code = MCP_CODE_SUCCESS,
    };

    switch(request.type) {
        case MCP_TYP_PROC_INT:
            LOG_ERROR("RESPONSABILE MENSA", "Il processo figlio [%6d] si e' interrotto inaspettatamente! Terminazione simulazione e rilascio risorse IPC!", request.client);
            return 0;

        case MCP_TYP_NEW_USRS:
            if(!CHECK_SIM_STATUS_FOR_NEW_USRS(stato_simulazione)) {
                response.status_code = MCP_CODE_OVERTIME;
            } else if(!inizializza_utenti(request.payload)) {
                response.status_code = MCP_CODE_ERROR;
            } else {
                if(!attendi_inizializzazione_utenti(request.payload)) {
                    response.status_code = MCP_CODE_ERROR;
                } else {
                    NOF_USERS += request.payload;
                    LOG_RSP(id_sem_stdout, "Sono stati creati %ld nuovi utenti!", request.payload);

                    if(sem_set_value(id_sem_sim_status, IDX_SEGNALA_UTENTI, NOF_USERS) != SEM_SUCCESS) {
                        LOG_ERROR("RESPONSABILE MENSA", "Impossibile impostare il valore del semaforo dello stato della simulazione!");
                        return 0;
                    }
                }
            }
            break;

        case MCP_TYP_COMM_DISRD:
            if(!CHECK_SIM_STATUS_FOR_COMM_DISRD(stato_simulazione)) {
                response.status_code = MCP_CODE_OVERTIME;
            } else {
                SIPRequest fake_sip_request = {
                    .type = SIP_TYP_COMM_DISRD,
                    .client = request.client,
                    .payload = request.payload
                };

                for(int i = 0; i < stazioni[TS_CASSA].posti_lavoro_totali; i++) {
                    if(mqueue_send(id_mqueue_srvc_utenti[TS_CASSA], fake_sip_request.type, &fake_sip_request, sizeof(fake_sip_request)) != MQUEUE_SUCCESS) {
                        LOG_ERROR("RESPONSABILE MENSA", "Impossibile inviare messaggi nella coda servizio utenti della stazione cassa!");
                        response.status_code = MCP_CODE_ERROR;
                        break;
                    }
                }
            }
            break;

        default:
            break;
    }

    if(mqueue_send(id_mqueue_comunicazioni_resp, response.type, &response, sizeof(MCPResponse)) != MQUEUE_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile inviare messaggi nella coda per la comunicazione con il responsabile!");
        return 0;
    }

    return (response.status_code != MCP_CODE_ERROR) ? 1 : 0;
}

int operazioni_chiusura_mensa(int *num_utenti_attesa) {
    *num_utenti_attesa = 0;

    // Costruzione richiesta SIP fasulla
    SIPRequest fake_request = {
        .type = SIP_TYP_INT_SRVC,
        .client = getpid(),
        .payload = 0,
    };

    // Fermo il terminale della timbratrice in modo che non accetti piu' utenti
    mqueue_broadcast(id_mqueue_ticket_utenti, fake_request.type, &fake_request, sizeof(fake_request), NOF_USERS);

    // Fermo il terminale dei tavoli in modo che non accetti piu' utenti
    mqueue_broadcast(id_mqueue_table_seats, fake_request.type, &fake_request, sizeof(fake_request), NOF_USERS);

    // Fermo gli operatori in modo che non accettino piu' utenti alle stazioni
    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        mqueue_broadcast(id_mqueue_srvc_utenti[s], fake_request.type, &fake_request, sizeof(fake_request), NOF_WORKERS);
    }

    // -- CONTEGGIO utenti --
    mqerr_t err;

    SIPRequest request;
    SIPResponse fake_response;

    // Conto gli utenti in attesa alla coda dei ticket
    do {
        err = mqueue_receive_nowait(id_mqueue_ticket_utenti, SIP_TYP_PROC_WAIT, &request, sizeof(request));

        switch(err) {
            case MQUEUE_SUCCESS:
                // Costruzione risposta fasulla
                fake_response = (SIPResponse){
                    .type = request.client,
                    .server = getpid(),
                    .status_code = SIP_CODE_STOP_WAIT,
                    .time_served = time_ns()
                };

                // Congedo l'utente
                mqueue_send(id_mqueue_ticket_utenti, fake_response.type, &fake_response, sizeof(fake_response));

                (*num_utenti_attesa)++;
                break;

            case MQUEUE_EMPTY_ERR:
                break;

            default:
                return 0;
        }
    } while(err != MQUEUE_EMPTY_ERR);

    // Conto gli utenti in attesa ai tavoli
    do {
        err = mqueue_receive_nowait(id_mqueue_table_seats, SIP_TYP_PROC_WAIT, &request, sizeof(request));

        switch(err) {
            case MQUEUE_SUCCESS:
                // Costruzione risposta fasulla
                fake_response = (SIPResponse){
                    .type = request.client,
                    .server = getpid(),
                    .status_code = SIP_CODE_STOP_WAIT,
                    .time_served = time_ns()
                };

                // Congedo l'utente
                mqueue_send(id_mqueue_table_seats, fake_response.type, &fake_response, sizeof(fake_response));

                (*num_utenti_attesa)++;
                break;

            case MQUEUE_EMPTY_ERR:
                break;

            default:
                return 0;
        }
    } while(err != MQUEUE_EMPTY_ERR);

    // Conto gli utenti in attesa alle stazioni primi, secondi, CAFFe' e cassa
    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        do {
            err = mqueue_receive_nowait(id_mqueue_srvc_utenti[s], SIP_TYP_PROC_WAIT, &request, sizeof(request));

            switch(err) {
                case MQUEUE_SUCCESS:
                    // Costruzione risposta fasulla
                    fake_response = (SIPResponse){
                        .type = request.client,
                        .server = getpid(),
                        .status_code = SIP_CODE_STOP_WAIT,
                        .time_served = time_ns()
                    };

                    // Congedo l'utente
                    mqueue_send(id_mqueue_srvc_utenti[s], fake_response.type, &fake_response, sizeof(fake_response));

                    (*num_utenti_attesa)++;
                    break;

                case MQUEUE_EMPTY_ERR:
                    break;

                default:
                    return 0;
            }

        } while(err != MQUEUE_EMPTY_ERR);
    }

    // -- CONGEDO operatori --
    WNPMessage fake_message = {
        .type = WNP_TYP_INT_WAIT,
        .peer = getpid(),
        .payload = -1,
    };

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        mqueue_broadcast(id_mqueue_seats_operatori[s], fake_message.type, &fake_message, sizeof(fake_message), NOF_WORKERS);
    }

    return 1;
}

// Funzione che resetta i valori dei semafori delle stazioni e dei tavoli
int resetta_ipc_nuovo_giorno(void) {
    // -- SEMAFORI --
    sem_set_value(id_sem_ticket_utenti, 0, 1);

    sem_set_value(id_sem_table_seats, 0, NOF_TABLE_SEATS);

    sem_set_all(id_sem_count_opr_wait, NUM_STAZIONI_DISTRIBUZIONE, 0);

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        sem_set_all(id_sem_seats_operatori[s], stazioni[s].posti_lavoro_totali, 1);
        sem_set_all(id_sem_srvc_utenti[s], stazioni[s].posti_lavoro_totali, 0);
    }

    // -- CODE MESSAGGI --
    mqueue_flush(id_mqueue_comunicazioni_resp);

    mqueue_flush(id_mqueue_ticket_utenti);

    mqueue_flush(id_mqueue_table_seats);

    mqueue_flush(id_mqueue_assegnazione_operatori);

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        mqueue_flush(id_mqueue_seats_operatori[s]);
        mqueue_flush(id_mqueue_srvc_utenti[s]);
    }

    return 1;
}

// Sblocca i processi figli dalla lock sul semaforo controllo stato simulazione
int segnala_processi_nuovo_stato(void) {
    if(sem_set_all(id_sem_sim_status, NUM_TIPO_PROCESSI, 0) != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore nell'impostazione del semaforo controllo stato simulazione!");
        return 0;
    }

    if(sem_set_value(id_sem_sim_status, IDX_SEGNALA_OPERATORI, NOF_WORKERS) != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore nell'impostazione del semaforo controllo stato simulazione!");
        return 0;
    }

    if(sem_set_value(id_sem_sim_status, IDX_SEGNALA_UTENTI, NOF_USERS) != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore nell'impostazione del semaforo controllo stato simulazione!");
        return 0;
    }

    if(sem_set_value(id_sem_sim_status, IDX_SEGNALA_TERMINALI, NUM_TERMINALI) != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore nell'impostazione del semaforo controllo stato simulazione!");
        return 0;
    }

    return 1;
}

// Funzione per gestire la simulazione. Simula un orologio per scandire il tempo e invia segnali opportuni
int simulazione_mensa(void) {
    // Orologio simulazione
    SimClock clock = {.clock = 0, .day = 1, .n_nano_secs = (uint64_t)N_NANO_SECS};
    // Flag verifica sovraccarico
    int sovraccarico = 0;
    // Numero utenti in attesa alle code
    int num_utenti_attesa = 0;

    if(!inizializza_csv_statistiche(NOME_CSV_STATISTICHE)) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore durante l'inizializzazione del file '%s'!", NOME_CSV_STATISTICHE);
        return 0;
    }

    do {
        if(compare_clock_time(&clock, 0, 0) == 0) {
            set_clock_time(&clock, CLK_START_DAY_HH, CLK_START_DAY_MM);
        }

        if(compare_clock_time(&clock, CLK_START_DAY_HH, CLK_START_DAY_MM) == 0) {
            // Inizio orario di lavoro degli operatori
            if(!resetta_ipc_nuovo_giorno()) {
                return 0;
            }
            sovraccarico = 0;

            if(shmem_write(&(int){SIM_STATUS_START_DAY}, &shmem_sim_status) != SHM_SUCCESS) {
                LOG_ERROR("RESPONSABILE MENSA", "Errore scrittura in memoria condivisa stato simulazione!");
                return 0;
            }

            LOG_RSP(id_sem_stdout, "(%02d:%02d) Inizio giorno %d. Tutti gli operatori si rechino al lavoro!", get_clock_hours(&clock), get_clock_minutes(&clock), clock.day);

            if(!segnala_processi_nuovo_stato()) {
                return 0;
            }

            if(!assegna_operatori(NOF_WORKERS)) {
                return 0;
            }
        }

        if(compare_clock_time(&clock, CLK_OPEN_HH, CLK_OPEN_MM) == 0) {
            // Orario di apertura della mensa agli utenti
            if(shmem_write(&(int){SIM_STATUS_OPEN}, &shmem_sim_status) != SHM_SUCCESS) {
                LOG_ERROR("RESPONSABILE MENSA", "Errore scrittura in memoria condivisa stato simulazione!");
                return 0;
            }

            LOG_RSP(id_sem_stdout, "(%02d:%02d) Apertura della mensa. Arrivano gli utenti!", get_clock_hours(&clock), get_clock_minutes(&clock));

            if(!segnala_processi_nuovo_stato()) {
                return 0;
            }
        }

        if(compare_clock_time(&clock, CLK_CLOSE_HH, CLK_CLOSE_MM) == 0) {
            // Orario di chiusura della mensa agli utenti
            if(shmem_write(&(int){SIM_STATUS_CLOSE}, &shmem_sim_status) != SHM_SUCCESS) {
                LOG_ERROR("RESPONSABILE MENSA", "Errore scrittura in memoria condivisa stato simulazione!");
                return 0;
            }

            LOG_RSP(id_sem_stdout, "(%02d:%02d) Chiusura della mensa. Tutti gli utenti sono pregati di lasciare la mensa!", get_clock_hours(&clock), get_clock_minutes(&clock));

            if(!segnala_processi_nuovo_stato()) {
                return 0;
            }

            if(!operazioni_chiusura_mensa(&num_utenti_attesa)) {
                return 0;
            }

            // Controllo sovraccarico
            if(num_utenti_attesa > OVERLOAD_THRESHOLD) {
                sovraccarico = 1;
            }
        }

        if(compare_clock_time(&clock, CLK_END_DAY_HH, CLK_END_DAY_MM) == 0) {
            // Fine orario lavoro operatori
            if(shmem_write(&(int){SIM_STATUS_END_DAY}, &shmem_sim_status) != SHM_SUCCESS) {
                LOG_ERROR("RESPONSABILE MENSA", "Errore scrittura in memoria condivisa stato simulazione!");
                return 0;
            }

            LOG_RSP(id_sem_stdout, "(%02d:%02d) Tutti gli operatori lascino le postazioni di lavoro!", get_clock_hours(&clock), get_clock_minutes(&clock));

            if(!segnala_processi_nuovo_stato()) {
                return 0;
            }

            // Attesa tempo necessario a non far sovrapporre l'output nel terminale
            sleep_ns(50e6);

            // Manipolazione statistiche
            if(shmem_read_lock(&stat, &shmem_statistiche) != SHM_SUCCESS) {
                LOG_ERROR("RESPONSABILE MENSA", "Errore lettura memoria condivisa statistiche!");
                return 0;
            }
            if(!operazioni_statistiche_fine_giornata(stdout, NOME_CSV_STATISTICHE, &stat, clock.day)) {
                LOG_ERROR("RESPONSABILE MENSA", "Errore durante la manipolazione giornaliera delle statistiche!");
                return 0;
            }
            if(shmem_write_release(&stat, &shmem_statistiche) != SHM_SUCCESS) {
                LOG_ERROR("RESPONSABILE MENSA", "Errore scrittura in memoria condivisa statistiche!");
                return 0;
            }

            if(sovraccarico) {
                break;
            }

            set_clock_time(&clock, 23, 59);
        }

        // Gestione refill stazioni primi e secondi
        if(in_range_clock_time(&clock, CLK_REFILL_STEP_MM, CLK_REFILL_START_HH, CLK_REFILL_START_MM, CLK_REFILL_END_HH, CLK_REFILL_END_MM)) {
            if(!refill_stazioni_primi_secondi(&clock)) {
                return 0;
            }
        }

        // Gestione comunicazioni dirette al RESPONSABILE
        if(!gestione_comunicazioni_in_entrata()) {
            return 0;
        }

        // Avanzamento orologio di un minuto simulato
        step_clock_time(&clock);
    } while(clock.day <= SIM_DURATION);

    if(!operazioni_statistiche_fine_simulazione(stdout, "./output/statistiche.csv", &stat, clock.day - (sovraccarico ? 0 : 1))) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore durante la manipolazione finale delle statistiche!");
        return 0;
    }

    // Stampa messaggio causa terminazione
    if(sovraccarico) {
        LOG_RSP(id_sem_stdout, "Fine simulazione causa SOVRACCARICO, numero utenti in attesa (%d) > soglia (%d)!", num_utenti_attesa, OVERLOAD_THRESHOLD);
    } else {
        LOG_RSP(id_sem_stdout, "Fine simulazione causa TIMEOUT, durata della simulazione %d giorni!", clock.day - 1);
    }

    return 1;
}

// Entry point del RESPONSABILE MENSA. Dirige la simulazione
int main(int argc, char *argv[]) {
    // -- DATI DEL RESPONSABILE MENSA --
    // File di configurazione e file del menu
    FILE *file_config_dati = NULL;
    FILE *file_menu = NULL;

    // -- INIZIALIZZAZIONI PRELIMINARI --
    // Impostazione funzione di uscita (libera risorse IPC e uccide i processi utente e operatore)
    atexit(libera_risorse_ipc);

    // Impostazione handle dei segnali
    handle_signal(SIGINT, signal_handler);
    handle_signal(SIGTERM, signal_handler);
    handle_signal(SIGTSTP, signal_handler);
    handle_signal(SIGQUIT, signal_handler);
    handle_signal(SIGHUP, signal_handler);
    handle_signal(SIGPIPE, SIG_IGN);

    // Generazione dell seed per numeri casuali
    srand(time(NULL) ^ getpid());

    // -- CONTROLLO SINOSSI DEL PROGRAMMA --
    // Controlli argomenti linea di comando
    if(argc != ARG_COUNT_RESPONSABILE_MENSA) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero di argomenti errato! SINOSSI: %s <file_chiave> <file_parametri> <file_menu>", argv[0]);
        exit(EXIT_FAILURE);
    }

    // Impostazione del percorso del file utilizzato da ftok()
    ftok_file_path = argv[1];

    // -- LETTURA DEI FILE DI CONFIGURAZIONE --
    // Lettura del file di configurazione
    if(!apertura_file(&file_config_dati, argv[2], "rt")) {
        exit(EXIT_FAILURE);
    }
    if(!recupero_dati(file_config_dati)) {
        exit(EXIT_FAILURE);
    }
    if(!chiusura_file(file_config_dati)) {
        exit(EXIT_FAILURE);
    }
    if(!controllo_parametri()) {
        exit(EXIT_FAILURE);
    }
    LOG_RSP(id_sem_stdout, "File di configurazione aperto e parametri caricati correttamente!");

    // Lettura del file menu'
    if(!apertura_file(&file_menu, argv[3], "rt")) {
        exit(EXIT_FAILURE);
    }
    if(!leggi_menu(file_menu)) {
        exit(EXIT_FAILURE);
    }
    if(!chiusura_file(file_menu)) {
        exit(EXIT_FAILURE);
    }
    LOG_RSP(id_sem_stdout, "File contenente il menu aperto e caricato correttamente!");

    // -- INIZIALIZZAZIONE RISORSE IPC --
    if(!inizializza_risorse_ipc()) {
        exit(EXIT_FAILURE);
    }
    LOG_RSP(id_sem_stdout, "Tutte le risorse IPC sono state inizializzate!");

    // -- CREAZIONE PROCESSI utente, operatore E terminale --
    // Creazione processi operatore
    if(!inizializza_operatori(NOF_WORKERS)) {
        exit(EXIT_FAILURE);
    }
    // Controllo che tutti gli operatori siano stati inizializzati
    if(!attendi_inizializzazione_operatori(NOF_WORKERS)) {
        exit(EXIT_FAILURE);
    }

    // Creazione processi utente
    if(!inizializza_utenti(NOF_USERS)) {
        exit(EXIT_FAILURE);
    }
    // Controllo che tutti gli utenti siano stati inizializzati
    if(!attendi_inizializzazione_utenti(NOF_USERS)) {
        exit(EXIT_FAILURE);
    }

    // Creazione processi terminale
    char *label_terminali[] = {TERM_LABEL_TICKET, TERM_LABEL_TABLES};
    if(!inizializza_terminali(label_terminali, NUM_TERMINALI)) {
        exit(EXIT_FAILURE);
    }
    // Controllo che tutti gli utenti siano stati inizializzati
    if(!attendi_inizializzazione_terminali(NUM_TERMINALI)) {
        exit(EXIT_FAILURE);
    }

    // -- INIZIO SIMULAZIONE --
    LOG_RSP(id_sem_stdout, "Inizio simulazione (1h di simulazione = %.0lfs)!", 60LL * N_NANO_SECS / 1e9);

    assegnazioni = (TipoStazione *)malloc(NOF_WORKERS * sizeof(TipoStazione));
    if(!assegnazioni) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile allocare l'array assegnazioni nell'heap!");
        return 0;
    }

    inizializza_array_assegnazioni(NOF_WORKERS);

    // Lancio simulazione
    if(!simulazione_mensa()) {
        exit(EXIT_FAILURE);
    }

    // -- FINE SIMULAZIONE --
    // Impostazione dello stato in memoria condivisa
    if(shmem_write(&(int){SIM_STATUS_END_SIM}, &shmem_sim_status) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore scrittura in memoria condivisa stato simulazione!");
        exit(EXIT_FAILURE);
    }

    // Impostazione semaforo controllo operatori per verifica terminazione
    if(sem_set_value(id_sem_ctrl_operatori, 0, NOF_WORKERS) != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore impostazione semaforo controllo operatori!");
        exit(EXIT_FAILURE);
    }

    // Invio del segnale fine simulazione ai soli operatori
    if(sem_set_value(id_sem_sim_status, IDX_SEGNALA_OPERATORI, NOF_WORKERS) != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore impostazione semaforo controllo stato simulazione!");
        return 0;
    }

    // Controllo terminazione processi operatore
    switch(sem_wait_zero(id_sem_ctrl_operatori, 0, TIMEOUT_VALUE_SEM)) {
        case SEM_SUCCESS:
            LOG_RSP(id_sem_stdout, "Tutti gli operatori sono stati terminati!");
            break;
        case SEM_TIMEOUT_ERR:
            LOG_ERROR("RESPONSABILE MENSA", "Non sono stati terminati tutti gli operatori, timeout raggiunto!");
            exit(EXIT_FAILURE);
        default:
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile effettuare l'attesa sul semaforo controllo operatori!");
            exit(EXIT_FAILURE);
    }

    // Impostazione semaforo controllo utenti per verifica terminazione
    if(sem_set_value(id_sem_ctrl_utenti, 0, NOF_USERS) != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile impostare il valore del semaforo controllo utenti!");
        exit(EXIT_FAILURE);
    }

    // Invio del segnale di fine simulazione ai soli utenti
    if(sem_set_value(id_sem_sim_status, IDX_SEGNALA_UTENTI, NOF_USERS) != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore impostazione semaforo controllo stato simulazione!");
        return 0;
    }

    // Controllo terminazione processi utente
    switch(sem_wait_zero(id_sem_ctrl_utenti, 0, TIMEOUT_VALUE_SEM)) {
        case SEM_SUCCESS:
            LOG_RSP(id_sem_stdout, "Tutti gli utenti sono stati terminati!");
            break;
        case SEM_TIMEOUT_ERR:
            LOG_ERROR("RESPONSABILE MENSA", "Non sono stati terminati tutti gli utenti, timeout raggiunto!");
            exit(EXIT_FAILURE);
        default:
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile effettuare l'attesa sul semaforo controllo utenti!");
            exit(EXIT_FAILURE);
    }

    // Impostazione semaforo controllo terminali per verifica terminazione
    if(sem_set_value(id_sem_ctrl_terminali, 0, NUM_TERMINALI) != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile impostare il valore del semaforo controllo terminali!");
        exit(EXIT_FAILURE);
    }

    // Invio del segnale di fine simulazione ai soli terminali
    if(sem_set_value(id_sem_sim_status, IDX_SEGNALA_TERMINALI, NUM_TERMINALI) != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore impostazione semaforo controllo stato simulazione!");
        return 0;
    }

    // Controllo terminazione processi terminale
    switch(sem_wait_zero(id_sem_ctrl_terminali, 0, TIMEOUT_VALUE_SEM)) {
        case SEM_SUCCESS:
            LOG_RSP(id_sem_stdout, "Tutti i terminali sono stati terminati!");
            break;
        case SEM_TIMEOUT_ERR:
            LOG_ERROR("RESPONSABILE MENSA", "Non sono stati terminati tutti i terminali, timeout raggiunto!");
            exit(EXIT_FAILURE);
        default:
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile effettuare l'attesa sul semaforo controllo terminali!");
            exit(EXIT_FAILURE);
    }

    sleep_ns(50e6);

    return EXIT_SUCCESS;
}
